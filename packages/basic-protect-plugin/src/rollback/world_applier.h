/// @file world_applier.h
/// Writes a list of blocks into the world a little at a time, so the server keeps its tick rate. Main thread only.
///
/// Rules it follows:
///   - A block is written only if its chunk is loaded right now (Bedrock silently ignores writes to unloaded chunks,
///     which would look like success). Blocks in unloaded chunks wait, and are reported as skipped after a while.
///   - Blocks already in the wanted state are left alone and counted as unchanged.
///   - Writes use no physics, so a rollback does not trigger cascades of falling sand or water.
///   - For undo, it can remember what each block was before it wrote.

#pragma once

#include "logging/chunk_key.h"
#include "logging/log_service.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <endstone/block/block_data.h>
#include <endstone/plugin/plugin.h>
#include <endstone/scheduler/task.h>
#include <functional>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace basic_protect {

struct BlockTarget {
    BlockPosition position;
    std::uint32_t type = 0;  ///< name id; 0 = air
    std::uint32_t state = 0; ///< name id of the block states; 0 = default
};

enum class ChangeStatus : std::uint8_t {
    Pending,   ///< not reached (only seen if the operation was cut short)
    Applied,   ///< the block was written
    Unchanged, ///< the block already was in the wanted state
    Failed,    ///< the block type or states are unknown to this server, or the write threw an error
    Unloaded,  ///< the chunk never loaded in time
};

/// What a block was before it was overwritten.
struct JournalEntry {
    BlockPosition position;
    std::uint32_t type = 0;
    std::uint32_t state = 0;
};

struct ApplyOutcome {
    std::vector<ChangeStatus> status;  ///< one per target, in the order given to start()
    std::vector<JournalEntry> journal; ///< one per Applied target, only when keep_journal was set
    std::chrono::milliseconds duration{0};
};

class WorldApplier {
public:
    using ProgressFn = std::function<void(std::size_t finished, std::size_t total)>;
    using DoneFn = std::function<void(ApplyOutcome)>;

    WorldApplier(endstone::Plugin &plugin, LogService &log);
    ~WorldApplier();
    WorldApplier(const WorldApplier &) = delete;
    WorldApplier &operator=(const WorldApplier &) = delete;

    [[nodiscard]] bool running() const
    {
        return running_;
    }

    /// Starts applying. Does nothing if already running. `done` is called once, on the main thread, from a later tick.
    void start(std::vector<BlockTarget> targets, bool keep_journal, ProgressFn progress, DoneFn done);

private:
    void tick();
    bool refreshLoadedChunks();
    [[nodiscard]] bool isLoaded(const BlockTarget &target) const;
    void apply(std::size_t index);
    const endstone::BlockData *blockData(std::uint32_t type, std::uint32_t state);
    void finish();
    void setStatus(std::size_t index, ChangeStatus status);

    endstone::Plugin &plugin_;
    LogService &log_;
    RollbackConfig settings_; // copied at start(), so a reload does not change a running operation

    bool running_ = false;
    bool keep_journal_ = false;
    std::vector<BlockTarget> targets_;
    std::vector<ChangeStatus> status_;
    std::vector<JournalEntry> journal_;
    std::size_t cursor_ = 0;           // next target to look at
    std::vector<std::size_t> waiting_; // targets whose chunk was not loaded
    std::size_t finished_ = 0;         // targets with a final status
    std::uint64_t ticks_ = 0;
    std::uint64_t next_waiting_check_ = 0;
    std::chrono::steady_clock::time_point started_;
    std::chrono::steady_clock::time_point last_progress_;
    std::chrono::steady_clock::time_point waiting_since_;
    bool has_waited_ = false;

    std::unordered_set<ChunkKey, ChunkKeyHash> loaded_;
    std::array<endstone::Dimension *, 3> dimensions_{};
    std::unordered_map<std::uint64_t, std::unique_ptr<endstone::BlockData>> data_cache_;

    ProgressFn progress_;
    DoneFn done_;
    std::shared_ptr<endstone::Task> task_;
};

} // namespace basic_protect
