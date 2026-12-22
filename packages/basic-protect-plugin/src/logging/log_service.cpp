#include "logging/log_service.h"

#include "logging/world_mapping.h"

#include <endstone/logger.h>
#include <endstone/scheduler/scheduler.h>
#include <endstone/server.h>
#include <filesystem>

namespace basic_protect {

namespace {

constexpr std::uint64_t kTicksPerSecond = 20;

} // namespace

LogService::LogService(endstone::Plugin &plugin, const ConfigHolder &config)
    : plugin_(plugin), config_(config), buffer_(config.config().storage.max_buffered_records), worker_(plugin)
{
}

std::string LogService::start()
{
    std::error_code error;
    std::filesystem::create_directories(plugin_.getDataFolder(), error);
    if (error) {
        return "Cannot create the data folder " + plugin_.getDataFolder().string() + ": " + error.message();
    }
    const std::filesystem::path path = plugin_.getDataFolder() / config().storage.database_file;

    auto opened = LogStore::open(path.string());
    if (!opened.ok()) {
        return opened.error + " (" + path.string() + ")";
    }
    store_ = std::move(opened.value);

    const auto saved_names = store_->loadNames();
    if (!saved_names.ok()) {
        store_.reset();
        return "Cannot read the saved names: " + saved_names.error;
    }
    names_.load(saved_names.value);

    endstone::Scheduler &scheduler = plugin_.getServer().getScheduler();
    // The worker is polled every other tick (0.1 s), which is the delay a lookup answer can have at most.
    worker_task_ = scheduler.runTaskTimer(
        plugin_,
        [this]() {
            worker_.tick();
        },
        1, 2);
    const auto flush_ticks = static_cast<std::uint64_t>(config().storage.flush_interval_seconds) * kTicksPerSecond;
    flush_task_ = scheduler.runTaskTimer(
        plugin_,
        [this]() {
            onFlushTimer();
        },
        flush_ticks, flush_ticks);
    constexpr std::uint64_t kTicksPerDay = std::uint64_t{24} * 3600 * kTicksPerSecond;
    purge_task_ = scheduler.runTaskTimer(
        plugin_,
        [this]() {
            purgeExpired();
        },
        kTicksPerDay, kTicksPerDay);

    // Refresh SQLite's statistics once per start; see LogStore::analyze.
    StorageWorker::Operation analyze;
    analyze.begin = [store = store_]() -> std::function<void()> {
        return [store]() {
            (void)store->analyze();
        };
    };
    analyze.finish = []() {};
    worker_.submit(std::move(analyze));
    purgeExpired();

    plugin_.getLogger().info("Log database ready: {} names loaded from {}", names_.size(), path.string());
    return {};
}

void LogService::stop()
{
    if (!store_) {
        return;
    }
    if (worker_task_) {
        worker_task_->cancel();
    }
    if (flush_task_) {
        flush_task_->cancel();
    }
    if (purge_task_) {
        purge_task_->cancel();
    }
    if (!worker_.drain(std::chrono::seconds(5))) {
        plugin_.getLogger().warning("A database operation was still running at shutdown; waiting for it to end.");
    }

    // The final write happens here, on the main thread: the server is stopping, so one short pause is fine.
    std::vector<LogRecord> records = buffer_.takeAll();
    const std::vector<NameEntry> names = names_.unsavedNames();
    if (!records.empty() || !names.empty()) {
        const StoreStatus status = store_->write(records, names);
        if (!status.ok()) {
            plugin_.getLogger().error("Could not save {} log records at shutdown: {}", records.size(), status.error);
        }
    }
    store_.reset();
}

std::uint32_t LogService::intern(std::string_view name)
{
    return names_.intern(name);
}

bool LogService::record(const LogRecord &record)
{
    if (!store_) {
        return false;
    }
    const bool accepted = buffer_.push(record);
    if (buffer_.size() >= config().storage.flush_threshold) {
        requestFlush();
    }
    return accepted;
}

void LogService::noteEventError()
{
    ++event_errors_;
}

LogService::Status LogService::status() const
{
    return Status{buffer_.size(), buffer_.dropped(), names_.size(), worker_.pending(),
                  written_,       flush_failures_,   event_errors_};
}

void LogService::requestFlush()
{
    if (flush_queued_ || !store_) {
        return;
    }
    flush_queued_ = true;

    auto state = std::make_shared<FlushState>();
    StorageWorker::Operation flush;
    flush.begin = [this, state]() -> std::function<void()> {
        flush_queued_ = false;
        state->records = buffer_.takeAll();
        state->names = names_.unsavedNames();
        if (state->records.empty() && state->names.empty()) {
            return {};
        }
        state->last_name_id = state->names.empty() ? 0 : state->names.back().id;
        return [store = store_, state]() {
            state->status = store->write(state->records, state->names);
        };
    };
    flush.finish = [this, state]() {
        onFlushFinished(*state);
    };
    worker_.submit(std::move(flush));
}

void LogService::onFlushTimer()
{
    warnAboutDrops();
    requestFlush();
}

void LogService::onFlushFinished(FlushState &state)
{
    if (state.status.ok()) {
        written_ += state.records.size();
        names_.markSaved(state.last_name_id);
        return;
    }
    // Keep the records and try again with the next flush. The buffer is bounded, so this cannot grow without limit.
    ++flush_failures_;
    buffer_.putBack(std::move(state.records));
    if (flush_failures_ == 1 || flush_failures_ % 10 == 0) {
        plugin_.getLogger().error("Writing the log failed ({} failures so far, will retry): {}", flush_failures_,
                                  state.status.error);
    }
}

void LogService::warnAboutDrops()
{
    const std::uint64_t dropped = buffer_.dropped();
    if (dropped > dropped_reported_) {
        plugin_.getLogger().warning(
            "The log buffer was full: {} records were dropped (the database is not keeping up).",
            dropped - dropped_reported_);
        dropped_reported_ = dropped;
    }
}

void LogService::purgeExpired()
{
    const int days = config().storage.retention_days;
    if (days <= 0 || !store_) {
        return;
    }
    const std::int64_t cutoff = unixNow() - std::int64_t{days} * 24 * 3600;
    auto result = std::make_shared<StoreResult<std::int64_t>>();
    runJob(
        [cutoff, result](LogStore &store) {
            *result = store.purgeBefore(cutoff);
            if (result->ok() && result->value > 0) {
                (void)store.analyze();
            }
        },
        [this, result, days]() {
            if (!result->ok()) {
                plugin_.getLogger().error("Deleting old log records failed: {}", result->error);
            }
            else if (result->value > 0) {
                plugin_.getLogger().info("Deleted {} log records older than {} days.", result->value, days);
            }
        });
}

void LogService::runJob(std::function<void(LogStore &)> work, std::function<void()> finish)
{
    if (!store_) {
        finish();
        return;
    }
    // Queued ahead of the job, so the database holds everything logged so far when the job runs.
    requestFlush();

    StorageWorker::Operation job;
    job.begin = [store = store_, work = std::move(work)]() -> std::function<void()> {
        return [store, work]() {
            work(*store);
        };
    };
    job.finish = std::move(finish);
    worker_.submit(std::move(job));
}

void LogService::runQuery(QueryRequest request, std::function<void(QueryOutcome)> done)
{
    auto outcome = std::make_shared<QueryOutcome>();
    if (!store_) {
        outcome->error = "The log is not running.";
        done(std::move(*outcome));
        return;
    }
    runJob(
        [request = std::move(request), outcome](LogStore &store) {
            if (request.want_rows) {
                auto rows = store.query(request.query);
                if (!rows.ok()) {
                    outcome->error = rows.error;
                    return;
                }
                outcome->records = std::move(rows.value);
            }
            LogQuery counting = request.query;
            counting.limit = 0;
            const auto total = store.count(counting);
            if (!total.ok()) {
                outcome->error = total.error;
                return;
            }
            outcome->total = total.value;
        },
        [outcome, done = std::move(done)]() {
            done(std::move(*outcome));
        });
}

} // namespace basic_protect
