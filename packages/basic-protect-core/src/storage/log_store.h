/// @file log_store.h
/// The on-disk log: one SQLite database in WAL mode. Writes arrive in batches (one transaction per flush) from an
/// async task; reads serve lookups and rollbacks. All methods take an internal lock, so two async tasks cannot
/// collide, and none of them touches the Endstone API.
///
/// Records are indexed by exact position and by actor. See docs/architecture.md for why.

#pragma once

#include "logging/log_record.h"
#include "logging/name_table.h"
#include "query/log_query.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct sqlite3;

namespace basic_protect {

struct StoreStatus {
    std::string error; ///< empty when the operation worked

    [[nodiscard]] bool ok() const
    {
        return error.empty();
    }
};

template <typename T>
struct StoreResult {
    T value{};
    std::string error;

    [[nodiscard]] bool ok() const
    {
        return error.empty();
    }
};

/// A record as read back from the database.
struct StoredRecord {
    std::int64_t id = 0;
    LogRecord record;
    bool rolled_back = false;
};

class LogStore {
public:
    /// The database format version this build writes and understands.
    static constexpr int kSchemaVersion = 1;

    /// Opens (or creates) the database. `path` may be ":memory:" for tests. A database written by a newer version
    /// of the plugin is refused rather than risked.
    [[nodiscard]] static StoreResult<std::unique_ptr<LogStore>> open(const std::string &path);

    ~LogStore();
    LogStore(const LogStore &) = delete;
    LogStore &operator=(const LogStore &) = delete;

    /// All names saved so far, to fill the NameTable at startup.
    [[nodiscard]] StoreResult<std::vector<NameEntry>> loadNames() const;

    /// Writes new names and records in one transaction: either all of them reach the database or none do. Writing
    /// the same name twice is harmless, so a failed flush can be retried as it is.
    [[nodiscard]] StoreStatus write(const std::vector<LogRecord> &records, const std::vector<NameEntry> &names);

    /// Called for each match; return false to stop early. The callback runs while the store is locked, so it must not
    /// call back into the store.
    using RecordCallback = std::function<bool(const StoredRecord &)>;
    [[nodiscard]] StoreStatus forEach(const LogQuery &query, const RecordCallback &callback) const;

    /// Collects matches into a vector. Set `query.limit`: an unlimited query on a big log uses a lot of memory.
    [[nodiscard]] StoreResult<std::vector<StoredRecord>> query(const LogQuery &query) const;

    [[nodiscard]] StoreResult<std::int64_t> count(const LogQuery &query) const;

    /// Marks records as rolled back (true) or active again (false). Done in one transaction.
    [[nodiscard]] StoreStatus setRolledBack(const std::vector<std::int64_t> &ids, bool rolled_back);

    /// Refreshes SQLite's statistics so it picks the best index for radius and actor searches. Measured on 1 million
    /// records, a rollback search by player and radius went from 80 ms to 24 ms, and the ANALYZE itself took about
    /// 150 ms per million records. Run it now and then (for example at startup and after a purge), from an async task.
    [[nodiscard]] StoreStatus analyze();

    /// Deletes every record older than `time` (Unix seconds). Returns how many were deleted.
    [[nodiscard]] StoreResult<std::int64_t> purgeBefore(std::int64_t time);

private:
    explicit LogStore(sqlite3 *db);
    [[nodiscard]] std::string prepareDatabase();

    sqlite3 *db_;
    mutable std::mutex mutex_;
};

} // namespace basic_protect
