/// @file log_service.h
/// Owns the log engine at runtime: the name table, the chunk buffer, the database and the timers that flush to it.
///
/// Threading: everything here runs on the main thread. The only code that runs elsewhere is the database work handed
/// to the StorageWorker, and it uses plain data only.

#pragma once

#include "config/config_holder.h"
#include "logging/chunk_buffer.h"
#include "logging/log_record.h"
#include "logging/name_table.h"
#include "logging/storage_worker.h"
#include "query/log_query.h"
#include "storage/log_store.h"

#include <cstdint>
#include <endstone/plugin/plugin.h>
#include <endstone/scheduler/task.h>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace basic_protect {

struct QueryRequest {
    LogQuery query;
    bool want_rows = true; ///< false: only count the matches
};

struct QueryOutcome {
    std::vector<StoredRecord> records; ///< up to query.limit rows
    std::int64_t total = 0;            ///< how many records match, ignoring the limit
    std::string error;                 ///< empty when the query worked
};

class LogService {
public:
    LogService(endstone::Plugin &plugin, const ConfigHolder &config);

    /// Opens the database and starts the timers. Returns an error message for the server log, or an empty string.
    [[nodiscard]] std::string start();

    /// Writes everything still buffered and closes the database. Safe to call when start() failed.
    void stop();

    /// The id for a player, cause or block name, added when new. Never call with text typed by a player.
    std::uint32_t intern(std::string_view name);

    /// Adds a record to the buffer. Returns false if it was dropped because the buffer is full or the log is stopped.
    bool record(const LogRecord &record);

    /// Runs `work` off-thread against the database and then `finish` on the main thread. Everything recorded before
    /// this call is written first. `work` must use plain data only (it may not call the Endstone API), and the store
    /// it receives must not be kept after it returns.
    void runJob(std::function<void(LogStore &)> work, std::function<void()> finish);

    /// Runs a query off-thread and calls `done` on the main thread with the result. Everything recorded before this
    /// call is written to the database first, so the result includes it.
    void runQuery(QueryRequest request, std::function<void(QueryOutcome)> done);

    [[nodiscard]] const NameTable &names() const
    {
        return names_;
    }
    /// Not const: rollback adds the names of blocks it finds in the world. Main thread only.
    [[nodiscard]] NameTable &names()
    {
        return names_;
    }
    /// The running configuration and ignore lists. Do not keep the references across a reload.
    [[nodiscard]] const PluginConfig &config() const
    {
        return config_.config();
    }
    [[nodiscard]] const RecordFilter &filter() const
    {
        return config_.filter();
    }

    /// Deletes records older than storage.retention_days, off-thread. Does nothing when that is 0.
    void purgeExpired();

    /// An event handler hit an unexpected error. Counted for /bp status instead of flooding the console.
    void noteEventError();

    struct Status {
        std::size_t buffered = 0;
        std::uint64_t dropped = 0;
        std::size_t names = 0;
        std::size_t pending_operations = 0;
        std::uint64_t written = 0;
        std::uint64_t flush_failures = 0;
        std::uint64_t event_errors = 0;
    };
    [[nodiscard]] Status status() const;

private:
    struct FlushState {
        std::vector<LogRecord> records;
        std::vector<NameEntry> names;
        std::uint32_t last_name_id = 0;
        StoreStatus status;
    };

    void requestFlush();
    void onFlushTimer();
    void onFlushFinished(FlushState &state);
    void warnAboutDrops();

    endstone::Plugin &plugin_;
    const ConfigHolder &config_;
    NameTable names_;
    ChunkBuffer buffer_;
    StorageWorker worker_;
    std::shared_ptr<LogStore> store_; // shared so an async task that outlives stop() still has a valid store
    std::shared_ptr<endstone::Task> worker_task_;
    std::shared_ptr<endstone::Task> flush_task_;
    std::shared_ptr<endstone::Task> purge_task_;
    bool flush_queued_ = false;
    std::uint64_t written_ = 0;
    std::uint64_t flush_failures_ = 0;
    std::uint64_t event_errors_ = 0;
    std::uint64_t dropped_reported_ = 0;
};

} // namespace basic_protect
