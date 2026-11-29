// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/stats/sqlitestore.h"

#include <sqlite3.h>

#include <fstream>

#include <algorithm>
#include <format>
#include <utility>

namespace cc::stats
{

namespace
{

using Statement = std::unique_ptr<sqlite3_stmt, int (*)(sqlite3_stmt *)>;

constexpr std::string_view schemaSql = R"(
CREATE TABLE IF NOT EXISTS meta(schema_version INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS session(
    id INTEGER PRIMARY KEY, kind TEXT NOT NULL, started_at TEXT NOT NULL, ended_at TEXT,
    project_id TEXT, app_version TEXT NOT NULL, heartbeat_at TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS event(
    id INTEGER PRIMARY KEY, session_id INTEGER NOT NULL REFERENCES session(id),
    at TEXT NOT NULL, type TEXT NOT NULL, payload TEXT NOT NULL);
CREATE INDEX IF NOT EXISTS event_type_at ON event(type, at);
)";

Result<Statement> prepare(sqlite3 *db, std::string_view sql, const std::string &subject)
{
    sqlite3_stmt *raw = nullptr;
    if (sqlite3_prepare_v2(db, sql.data(), static_cast<int>(sql.size()), &raw, nullptr) != SQLITE_OK) {
        return fail(ErrorCode::FileCorrupt, subject, sqlite3_errmsg(db));
    }
    return Statement(raw, &sqlite3_finalize);
}

/// Binds UTF-8 text without copying: the caller keeps it alive until the statement has stepped.
void bindText(sqlite3_stmt *stmt, int index, std::string_view text)
{
    sqlite3_bind_text(stmt, index, text.data(), static_cast<int>(text.size()), nullptr);
}

std::string columnText(sqlite3_stmt *stmt, int column)
{
    const auto *bytes = static_cast<const char *>(sqlite3_column_blob(stmt, column));
    if (bytes == nullptr) {
        return {};
    }
    return {bytes, static_cast<std::size_t>(sqlite3_column_bytes(stmt, column))};
}

/// Runs a statement that returns no rows.
Result<void> stepDone(sqlite3 *db, sqlite3_stmt *stmt, const std::string &subject)
{
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        return fail(ErrorCode::WriteFailed, subject, sqlite3_errmsg(db));
    }
    return {};
}

/// Hands every row to `onRow`; a step error becomes the Result.
template<typename OnRow>
Result<void> forEachRow(sqlite3 *db, sqlite3_stmt *stmt, const std::string &subject, OnRow onRow)
{
    int step = sqlite3_step(stmt);
    while (step == SQLITE_ROW) {
        onRow(stmt);
        step = sqlite3_step(stmt);
    }
    if (step != SQLITE_DONE) {
        return fail(ErrorCode::FileCorrupt, subject, sqlite3_errmsg(db));
    }
    return {};
}

/// Adds the keys[] of one routine.module.start payload to the coverage table.
void countKeys(const nlohmann::json &payload, KeyCoverage &coverage)
{
    if (!payload.is_object() || !payload.contains("keys") || !payload["keys"].is_array()) {
        return;
    }
    std::map<std::string, int> &perKey = coverage[payload.value("module", std::string())];
    for (const nlohmann::json &key : payload["keys"]) {
        if (key.is_string()) {
            ++perKey[key.get<std::string>()];
        }
    }
}

/// (session, module) -> the largest running total seen so far, walking tick and stop rows in time order.
using RunningTotals = std::map<std::pair<long long, std::string>, int>;

/// The seconds a tick or stop row adds: how far its running total grew past what the (session, module) had
/// reported before (a tick repeats the total, the stop after it adds the remainder). A stale or repeated
/// total adds nothing.
int grownSeconds(RunningTotals &seen, long long session, const nlohmann::json &payload)
{
    int &largest = seen[{session, payload.value("module", std::string())}];
    const int elapsed = payload.value("elapsed", 0);
    const int grown = std::max(0, elapsed - largest);
    largest = std::max(largest, elapsed);
    return grown;
}

std::string utf8(const std::filesystem::path &path)
{
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

} // namespace

void SqliteStatsStore::Closer::operator()(sqlite3 *db) const
{
    sqlite3_close(db);
}

SqliteStatsStore::SqliteStatsStore(Clock clock, const std::chrono::time_zone *zone)
    : m_clock(std::move(clock))
    , m_zone(zone)
{
}

SqliteStatsStore::~SqliteStatsStore() = default;

TimePoint SqliteStatsStore::systemClock()
{
    return std::chrono::system_clock::now();
}

std::string SqliteStatsStore::formatUtc(TimePoint time)
{
    return std::format("{:%FT%TZ}", std::chrono::floor<std::chrono::seconds>(time));
}

std::string SqliteStatsStore::now() const
{
    return formatUtc(m_clock());
}

bool SqliteStatsStore::isOpen() const
{
    return m_db != nullptr;
}

const std::string &SqliteStatsStore::lastError() const
{
    return m_lastError;
}

Result<void> SqliteStatsStore::exec(std::string_view sql) const
{
    const std::string text(sql);
    char *message = nullptr;
    if (sqlite3_exec(m_db.get(), text.c_str(), nullptr, nullptr, &message) != SQLITE_OK) {
        std::string detail = message == nullptr ? std::string() : std::string(message);
        sqlite3_free(message);
        return fail(ErrorCode::WriteFailed, m_path, std::move(detail));
    }
    return {};
}

Result<void> SqliteStatsStore::open(const std::filesystem::path &path)
{
    m_path = utf8(path);
    sqlite3 *raw = nullptr;
    const int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;
    if (sqlite3_open_v2(m_path.c_str(), &raw, flags, nullptr) != SQLITE_OK) {
        const std::string detail = raw == nullptr ? std::string("out of memory") : std::string(sqlite3_errmsg(raw));
        sqlite3_close(raw);
        return fail(ErrorCode::FileCorrupt, m_path, detail);
    }
    m_db.reset(raw);
    if (auto r = migrate(); !r) {
        m_db.reset();
        return r;
    }
    // A session a crash left open ends at its last heartbeat (stats.md section 7).
    return exec("UPDATE session SET ended_at = heartbeat_at WHERE ended_at IS NULL");
}

Result<void> SqliteStatsStore::migrate() const
{
    if (auto r = exec(schemaSql); !r) {
        return r;
    }
    auto stmt = prepare(m_db.get(), "SELECT schema_version FROM meta LIMIT 1", m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    const int step = sqlite3_step(stmt->get());
    if (step == SQLITE_ROW) {
        const int version = sqlite3_column_int(stmt->get(), 0);
        if (version > schemaVersion) {
            return fail(ErrorCode::SchemaTooNew, m_path, "schema_version " + std::to_string(version));
        }
        return {}; // version 1 is the only one so far; later versions upgrade here, in order
    }
    if (step != SQLITE_DONE) {
        return fail(ErrorCode::FileCorrupt, m_path, sqlite3_errmsg(m_db.get()));
    }
    return exec("INSERT INTO meta(schema_version) VALUES (" + std::to_string(schemaVersion) + ")");
}

Result<void> SqliteStatsStore::beginSession(std::string_view kind, std::string_view appVersion)
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    if (auto r = endSession(); !r) {
        return r;
    }
    auto stmt = prepare(m_db.get(),
                        "INSERT INTO session(kind, started_at, app_version, heartbeat_at) VALUES (?, ?, ?, ?)",
                        m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    const std::string at = now();
    bindText(stmt->get(), 1, kind);
    bindText(stmt->get(), 2, at);
    bindText(stmt->get(), 3, appVersion);
    bindText(stmt->get(), 4, at);
    if (auto r = stepDone(m_db.get(), stmt->get(), m_path); !r) {
        return r;
    }
    m_sessionId = sqlite3_last_insert_rowid(m_db.get());
    return {};
}

Result<void> SqliteStatsStore::endSession()
{
    if (m_sessionId == 0) {
        return {};
    }
    auto stmt = prepare(m_db.get(), "UPDATE session SET ended_at = ?, heartbeat_at = ? WHERE id = ?", m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    const std::string at = now();
    bindText(stmt->get(), 1, at);
    bindText(stmt->get(), 2, at);
    sqlite3_bind_int64(stmt->get(), 3, m_sessionId);
    m_sessionId = 0;
    return stepDone(m_db.get(), stmt->get(), m_path);
}

void SqliteStatsStore::record(const StatsEvent &event)
{
    if (m_sessionId == 0) {
        m_lastError = "no open session";
        return;
    }
    auto insert = prepare(m_db.get(), "INSERT INTO event(session_id, at, type, payload) VALUES (?, ?, ?, ?)", m_path);
    auto heartbeat = prepare(m_db.get(), "UPDATE session SET heartbeat_at = ? WHERE id = ?", m_path);
    if (!insert || !heartbeat) {
        m_lastError = insert ? heartbeat.error().detail : insert.error().detail;
        return;
    }
    const std::string at = now();
    const std::string payload = event.payload.dump();
    sqlite3_bind_int64(insert->get(), 1, m_sessionId);
    bindText(insert->get(), 2, at);
    bindText(insert->get(), 3, event.type);
    bindText(insert->get(), 4, payload);
    bindText(heartbeat->get(), 1, at);
    sqlite3_bind_int64(heartbeat->get(), 2, m_sessionId);
    for (sqlite3_stmt *stmt : {insert->get(), heartbeat->get()}) {
        if (auto r = stepDone(m_db.get(), stmt, m_path); !r) {
            m_lastError = r.error().detail;
            return;
        }
    }
    m_lastError.clear();
}

Result<SecondsPerModule> SqliteStatsStore::routineSecondsPerModule(TimePoint since) const
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    // Every row, not only those after `since`: a module that ran across midnight reported part of its running
    // total before the window, and only the growth reported inside the window counts (as routineSecondsPerDay).
    auto stmt =
        prepare(m_db.get(), "SELECT session_id, at, payload FROM event WHERE type IN (?, ?) ORDER BY at, id", m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    bindText(stmt->get(), 1, event::routineTimerTick);
    bindText(stmt->get(), 2, event::routineModuleStop);
    const std::string from = formatUtc(since); // the stored ISO-8601 UTC text orders like the instants
    RunningTotals seen;
    SecondsPerModule total;
    const auto r = forEachRow(m_db.get(), stmt->get(), m_path, [&seen, &total, &from](sqlite3_stmt *row) {
        const nlohmann::json payload = nlohmann::json::parse(columnText(row, 2), nullptr, false);
        if (!payload.is_object()) {
            return;
        }
        const int grown = grownSeconds(seen, sqlite3_column_int64(row, 0), payload);
        if (grown > 0 && columnText(row, 1) >= from) {
            total[payload.value("module", std::string())] += grown;
        }
    });
    if (!r) {
        return std::unexpected(r.error());
    }
    return total;
}

Result<SecondsPerDay> SqliteStatsStore::routineSecondsPerDay() const
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    // strftime('%s') turns the stored ISO-8601 UTC text into epoch seconds; rows come in time order so each
    // increase of a (session, module) running total is credited to the local day it was reported on.
    auto stmt = prepare(m_db.get(),
                        "SELECT session_id, CAST(strftime('%s', at) AS INTEGER), payload FROM event "
                        "WHERE type IN (?, ?) ORDER BY at, id",
                        m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    bindText(stmt->get(), 1, event::routineTimerTick);
    bindText(stmt->get(), 2, event::routineModuleStop);
    RunningTotals seen;
    SecondsPerDay perDay;
    const auto r = forEachRow(m_db.get(), stmt->get(), m_path, [this, &seen, &perDay](sqlite3_stmt *row) {
        const nlohmann::json payload = nlohmann::json::parse(columnText(row, 2), nullptr, false);
        if (!payload.is_object()) {
            return;
        }
        const int grown = grownSeconds(seen, sqlite3_column_int64(row, 0), payload);
        if (grown > 0) {
            const TimePoint at{std::chrono::seconds(sqlite3_column_int64(row, 1))};
            perDay[localDayOf(at, m_zone)] += grown;
        }
    });
    if (!r) {
        return std::unexpected(r.error());
    }
    return perDay;
}

namespace
{

/// Rows of start, tick and stop in time order become runs: a start opens one per (session, module), the
/// growth of the running total lands in the open run, and a stop closes it.
class RunCollector
{
public:
    void row(long long session, long long at, std::string_view type, const nlohmann::json &payload)
    {
        const std::string module = payload.value("module", std::string());
        if (type == event::routineModuleStart) {
            m_open[{session, module}] = m_runs.size();
            m_runs.push_back(RoutineRun{TimePoint{std::chrono::seconds(at)},
                                        module,
                                        payload.value("mode", std::string()),
                                        payload.value("keys", std::vector<std::string>{}),
                                        0});
            return;
        }
        const int grown = grownSeconds(m_seen, session, payload);
        const auto it = m_open.find({session, module});
        if (it == m_open.end()) {
            return;
        }
        m_runs[it->second].seconds += grown;
        if (type == event::routineModuleStop) {
            m_open.erase(it);
        }
    }

    [[nodiscard]] std::vector<RoutineRun> newestFirst() &&
    {
        std::ranges::reverse(m_runs);
        return std::move(m_runs);
    }

private:
    RunningTotals m_seen;
    std::map<std::pair<long long, std::string>, std::size_t> m_open;
    std::vector<RoutineRun> m_runs;
};

} // namespace

Result<std::vector<RoutineRun>> SqliteStatsStore::routineRuns() const
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    auto stmt = prepare(m_db.get(),
                        "SELECT session_id, CAST(strftime('%s', at) AS INTEGER), type, payload FROM event "
                        "WHERE type IN (?, ?, ?) ORDER BY at, id",
                        m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    bindText(stmt->get(), 1, event::routineModuleStart);
    bindText(stmt->get(), 2, event::routineTimerTick);
    bindText(stmt->get(), 3, event::routineModuleStop);
    RunCollector runs;
    const auto r = forEachRow(m_db.get(), stmt->get(), m_path, [&runs](sqlite3_stmt *row) {
        const nlohmann::json payload = nlohmann::json::parse(columnText(row, 3), nullptr, false);
        if (payload.is_object()) {
            runs.row(sqlite3_column_int64(row, 0), sqlite3_column_int64(row, 1), columnText(row, 2), payload);
        }
    });
    if (!r) {
        return std::unexpected(r.error());
    }
    return std::move(runs).newestFirst();
}

/// The open session survives so recording goes on; everything else goes in one transaction.
Result<void> SqliteStatsStore::clearAll()
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    const std::string keep = std::to_string(m_sessionId); // a number, never user text
    return exec("BEGIN; DELETE FROM event; DELETE FROM session WHERE id <> " + keep + "; COMMIT;");
}

Result<KeyCoverage> SqliteStatsStore::routineKeyCoverage(TimePoint since) const
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    auto stmt = prepare(m_db.get(), "SELECT payload FROM event WHERE at >= ? AND type = ?", m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    const std::string from = formatUtc(since);
    bindText(stmt->get(), 1, from);
    bindText(stmt->get(), 2, event::routineModuleStart);
    KeyCoverage coverage;
    const auto r = forEachRow(m_db.get(), stmt->get(), m_path, [&coverage](sqlite3_stmt *row) {
        countKeys(nlohmann::json::parse(columnText(row, 0), nullptr, false), coverage);
    });
    if (!r) {
        return std::unexpected(r.error());
    }
    return coverage;
}

namespace
{

/// Folds one copy.loop.stop payload into the loop's row (stats.md section 4 copy events).
void addLoopStop(const nlohmann::json &payload, CopyLoopStatsByRange &byRange)
{
    const std::string range = payload.value("range_id", nlohmann::json(nullptr)).is_string()
        ? payload["range_id"].get<std::string>()
        : std::string();
    CopyLoopStats &row = byRange[range];
    row.plays += 1;
    row.seconds += payload.value("duration", 0);
    row.repeats += payload.value("repeats", 0);
    const int speed = payload.value("speed_pct", 0);
    row.maxSpeedPct = std::max(row.maxSpeedPct, speed);
    row.lastSpeedPct = speed; // rows come in time order
}

} // namespace

/// copy.loop.stop rows of the project at or after `since`; the project id lives in the payload, so the
/// filter runs here (the session table's project_id column stays unused until sessions are per project).
Result<int> SqliteStatsStore::copyProjectSeconds(const std::string &projectId, TimePoint since) const
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    auto stmt = prepare(m_db.get(), "SELECT payload FROM event WHERE at >= ? AND type = ?", m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    const std::string from = formatUtc(since);
    bindText(stmt->get(), 1, from);
    bindText(stmt->get(), 2, event::copyLoopStop);
    int seconds = 0;
    const auto r = forEachRow(m_db.get(), stmt->get(), m_path, [&](sqlite3_stmt *row) {
        const nlohmann::json payload = nlohmann::json::parse(columnText(row, 0), nullptr, false);
        if (payload.is_object() && payload.value("project_id", std::string()) == projectId) {
            seconds += payload.value("duration", 0);
        }
    });
    if (!r) {
        return std::unexpected(r.error());
    }
    return seconds;
}

Result<CopyLoopStatsByRange> SqliteStatsStore::copyLoopStats(const std::string &projectId) const
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    auto stmt = prepare(m_db.get(), "SELECT payload FROM event WHERE type = ? ORDER BY at, id", m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    bindText(stmt->get(), 1, event::copyLoopStop);
    CopyLoopStatsByRange byRange;
    const auto r = forEachRow(m_db.get(), stmt->get(), m_path, [&](sqlite3_stmt *row) {
        const nlohmann::json payload = nlohmann::json::parse(columnText(row, 0), nullptr, false);
        if (payload.is_object() && payload.value("project_id", std::string()) == projectId) {
            addLoopStop(payload, byRange);
        }
    });
    if (!r) {
        return std::unexpected(r.error());
    }
    return byRange;
}

namespace
{

/// Walks the stage-changing events of one session in time order and credits each interval to the stage the
/// project was in (copy-spec.md section 8: time comes from session, stage entry and loops).
class StageWalk
{
public:
    StageWalk(std::string projectId, SecondsPerStage &out)
        : m_projectId(std::move(projectId))
        , m_out(&out)
    {
    }

    void event(long long session, long long at, const nlohmann::json &payload, long long sessionEnd)
    {
        if (session != m_session) {
            closeAt(m_sessionEnd);
            m_session = session;
            m_sessionEnd = sessionEnd;
        }
        closeAt(at);
        m_project = payload.value("project_id", std::string());
        m_stage = payload.value("stage", 1);
        m_since = at;
        m_open = true;
    }

    void finish()
    {
        closeAt(m_sessionEnd);
    }

private:
    void closeAt(long long at)
    {
        if (m_open && m_project == m_projectId && at > m_since) {
            (*m_out)[m_stage] += static_cast<int>(at - m_since);
        }
        m_open = false;
    }

    std::string m_projectId;
    SecondsPerStage *m_out;
    long long m_session = -1;
    long long m_sessionEnd = 0;
    std::string m_project;
    int m_stage = 1;
    long long m_since = 0;
    bool m_open = false;
};

} // namespace

Result<SecondsPerStage> SqliteStatsStore::copyStageSeconds(const std::string &projectId) const
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    auto stmt = prepare(m_db.get(),
                        "SELECT e.session_id, CAST(strftime('%s', e.at) AS INTEGER), e.payload, "
                        "CAST(strftime('%s', COALESCE(s.ended_at, ?)) AS INTEGER) "
                        "FROM event e JOIN session s ON s.id = e.session_id "
                        "WHERE e.type IN (?, ?) ORDER BY e.session_id, e.at, e.id",
                        m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    const std::string now = formatUtc(m_clock()); // an open session (this run) ends now
    bindText(stmt->get(), 1, now);
    bindText(stmt->get(), 2, event::copyProjectOpen);
    bindText(stmt->get(), 3, event::copyStageEnter);
    SecondsPerStage perStage;
    StageWalk walk(projectId, perStage);
    const auto r = forEachRow(m_db.get(), stmt->get(), m_path, [&walk](sqlite3_stmt *row) {
        const nlohmann::json payload = nlohmann::json::parse(columnText(row, 2), nullptr, false);
        if (payload.is_object()) {
            walk.event(sqlite3_column_int64(row, 0),
                       sqlite3_column_int64(row, 1),
                       payload,
                       sqlite3_column_int64(row, 3));
        }
    });
    if (!r) {
        return std::unexpected(r.error());
    }
    walk.finish();
    return perStage;
}

namespace
{

/// RFC 4180: quotes around every field, inner quotes doubled.
std::string csvField(const std::string &text)
{
    std::string out = "\"";
    for (const char c : text) {
        out += c;
        if (c == '"') {
            out += '"';
        }
    }
    return out + "\"";
}

} // namespace

Result<void> SqliteStatsStore::exportCsv(const std::filesystem::path &path) const
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    auto stmt = prepare(m_db.get(),
                        "SELECT e.id, e.session_id, s.kind, COALESCE(s.project_id, ''), e.at, e.type, e.payload "
                        "FROM event e JOIN session s ON s.id = e.session_id ORDER BY e.id",
                        m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        return fail(ErrorCode::WriteFailed, path.string());
    }
    file << "id,session,kind,project,at,type,payload\n";
    const auto r = forEachRow(m_db.get(), stmt->get(), m_path, [&file](sqlite3_stmt *row) {
        file << sqlite3_column_int64(row, 0) << ',' << sqlite3_column_int64(row, 1) << ','
             << csvField(columnText(row, 2)) << ',' << csvField(columnText(row, 3)) << ','
             << csvField(columnText(row, 4)) << ',' << csvField(columnText(row, 5)) << ','
             << csvField(columnText(row, 6)) << '\n';
    });
    if (!r) {
        return std::unexpected(r.error());
    }
    return file.good() ? Result<void>{} : fail(ErrorCode::WriteFailed, path.string());
}

Result<std::vector<SessionInfo>> SqliteStatsStore::sessions() const
{
    if (!isOpen()) {
        return fail(ErrorCode::Unsupported, m_path, "store not open");
    }
    auto stmt = prepare(m_db.get(), "SELECT id, kind, started_at, ended_at FROM session ORDER BY id", m_path);
    if (!stmt) {
        return std::unexpected(stmt.error());
    }
    std::vector<SessionInfo> rows;
    const auto r = forEachRow(m_db.get(), stmt->get(), m_path, [&rows](sqlite3_stmt *row) {
        rows.push_back(
            SessionInfo{sqlite3_column_int64(row, 0), columnText(row, 1), columnText(row, 2), columnText(row, 3)});
    });
    if (!r) {
        return std::unexpected(r.error());
    }
    return rows;
}

} // namespace cc::stats
