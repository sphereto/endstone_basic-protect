#include "rollback/world_applier.h"

#include "logging/block_states.h"
#include "logging/world_mapping.h"

#include <endstone/block/block.h>
#include <endstone/level/chunk.h>
#include <endstone/level/dimension.h>
#include <endstone/level/level.h>
#include <endstone/logger.h>
#include <endstone/scheduler/scheduler.h>
#include <endstone/server.h>

namespace basic_protect {

namespace {

constexpr const char *kAir = "minecraft:air";

std::uint64_t cacheKey(std::uint32_t type, std::uint32_t state)
{
    return (static_cast<std::uint64_t>(type) << 32) | state;
}

} // namespace

WorldApplier::WorldApplier(endstone::Plugin &plugin, LogService &log) : plugin_(plugin), log_(log) {}

WorldApplier::~WorldApplier()
{
    if (task_) {
        task_->cancel();
    }
}

void WorldApplier::start(std::vector<BlockTarget> targets, bool keep_journal, ProgressFn progress, DoneFn done)
{
    if (running_) {
        return;
    }
    settings_ = log_.config().rollback;
    targets_ = std::move(targets);
    status_.assign(targets_.size(), ChangeStatus::Pending);
    journal_.clear();
    waiting_.clear();
    cursor_ = 0;
    finished_ = 0;
    ticks_ = 0;
    next_waiting_check_ = 0;
    has_waited_ = false;
    keep_journal_ = keep_journal;
    progress_ = std::move(progress);
    done_ = std::move(done);
    started_ = last_progress_ = std::chrono::steady_clock::now();
    running_ = true;
    task_ = plugin_.getServer().getScheduler().runTaskTimer(
        plugin_,
        [this]() {
            tick();
        },
        1, 1);
}

bool WorldApplier::refreshLoadedChunks()
{
    // Rebuilt every tick: a chunk that was loaded a second ago may be gone, and writing to it would silently do
    // nothing. Checking and writing in the same tick keeps the two consistent.
    loaded_.clear();
    dimensions_.fill(nullptr);
    endstone::Level *level = plugin_.getServer().getLevel();
    if (level == nullptr) {
        return false;
    }
    for (endstone::Dimension *dimension : level->getDimensions()) {
        const auto type = toLogDimension(dimension->getType());
        if (!type) {
            continue;
        }
        dimensions_[static_cast<std::size_t>(*type)] = dimension;
        for (const auto &chunk : dimension->getLoadedChunks()) {
            loaded_.insert(ChunkKey{*type, chunk->getX(), chunk->getZ()});
        }
    }
    return true;
}

bool WorldApplier::isLoaded(const BlockTarget &target) const
{
    return loaded_.contains(ChunkKey::fromBlock(target.position.dimension, target.position.x, target.position.z));
}

void WorldApplier::setStatus(std::size_t index, ChangeStatus status)
{
    status_[index] = status;
    ++finished_;
}

const endstone::BlockData *WorldApplier::blockData(std::uint32_t type, std::uint32_t state)
{
    const std::uint64_t key = cacheKey(type, state);
    if (const auto cached = data_cache_.find(key); cached != data_cache_.end()) {
        return cached->second.get();
    }
    std::unique_ptr<endstone::BlockData> created;
    try {
        const std::string type_name = type == 0 ? std::string(kAir) : std::string(log_.names().name(type));
        if (!type_name.empty()) {
            endstone::BlockStates states;
            bool readable = true;
            if (state != 0) {
                if (const auto parsed = parseBlockStates(log_.names().name(state))) {
                    for (const BlockStateValue &entry : *parsed) {
                        states.emplace(entry.name, entry.value);
                    }
                }
                else {
                    readable = false; // damaged text: never guess a different block
                }
            }
            if (readable) {
                created = states.empty() ? plugin_.getServer().createBlockData(type_name)
                                         : plugin_.getServer().createBlockData(type_name, std::move(states));
            }
        }
    }
    catch (...) {
        created.reset(); // a block this server does not know
    }
    return data_cache_.emplace(key, std::move(created)).first->second.get();
}

void WorldApplier::apply(std::size_t index)
{
    const BlockTarget &target = targets_[index];
    try {
        endstone::Dimension *dimension = dimensions_[static_cast<std::size_t>(target.position.dimension)];
        if (dimension == nullptr) {
            setStatus(index, ChangeStatus::Failed);
            return;
        }
        const auto block = dimension->getBlockAt(target.position.x, target.position.y, target.position.z);

        const std::string current_name = block->getType();
        const auto current_data = block->getData();
        const std::uint32_t current_type = current_name == kAir ? 0 : log_.names().intern(current_name);
        const std::uint32_t current_state =
            (current_type != 0 && current_data) ? log_.names().intern(encodeStates(current_data->getBlockStates())) : 0;
        if (current_type == target.type && current_state == target.state) {
            setStatus(index, ChangeStatus::Unchanged);
            return;
        }

        const endstone::BlockData *replacement = blockData(target.type, target.state);
        if (replacement == nullptr) {
            setStatus(index, ChangeStatus::Failed);
            return;
        }
        block->setData(*replacement, false);
        if (keep_journal_) {
            journal_.push_back(JournalEntry{target.position, current_type, current_state});
        }
        setStatus(index, ChangeStatus::Applied);
    }
    catch (...) {
        setStatus(index, ChangeStatus::Failed);
    }
}

void WorldApplier::tick()
{
    if (!running_) {
        return;
    }
    ++ticks_;
    // While only waiting for chunks to load there is nothing to write on most ticks, so skip the chunk scan then.
    const bool needs_world = cursor_ < targets_.size() || !has_waited_ || ticks_ >= next_waiting_check_;
    if (needs_world && !refreshLoadedChunks()) {
        plugin_.getLogger().error("Rollback stopped: the world is not available.");
        finish();
        return;
    }

    const auto tick_start = std::chrono::steady_clock::now();
    std::size_t handled = 0;
    const auto withinBudget = [&]() {
        if (handled >= settings_.max_changes_per_tick) {
            return false;
        }
        // Reading the clock is not free, so look at it every 32 blocks.
        return (handled % 32 != 0) ||
               (std::chrono::steady_clock::now() - tick_start < std::chrono::milliseconds(settings_.tick_budget_ms));
    };

    while (cursor_ < targets_.size() && withinBudget()) {
        const std::size_t index = cursor_++;
        ++handled;
        if (isLoaded(targets_[index])) {
            apply(index);
        }
        else {
            waiting_.push_back(index);
        }
    }

    // Everything was looked at once. Blocks in unloaded chunks get another try about once a second.
    if (cursor_ >= targets_.size() && !waiting_.empty()) {
        const auto now = std::chrono::steady_clock::now();
        if (!has_waited_) {
            has_waited_ = true;
            waiting_since_ = now;
            next_waiting_check_ = ticks_ + 20;
        }
        else if (now - waiting_since_ >= std::chrono::seconds(settings_.unloaded_chunk_wait_seconds)) {
            for (const std::size_t index : waiting_) {
                setStatus(index, ChangeStatus::Unloaded);
            }
            waiting_.clear();
        }
        else if (ticks_ >= next_waiting_check_) {
            next_waiting_check_ = ticks_ + 20;
            std::vector<std::size_t> still_waiting;
            for (std::size_t i = 0; i < waiting_.size(); ++i) {
                if (!withinBudget()) {
                    still_waiting.insert(still_waiting.end(), waiting_.begin() + static_cast<std::ptrdiff_t>(i),
                                         waiting_.end());
                    next_waiting_check_ = ticks_ + 1; // not done: continue next tick
                    break;
                }
                ++handled;
                if (isLoaded(targets_[waiting_[i]])) {
                    apply(waiting_[i]);
                }
                else {
                    still_waiting.push_back(waiting_[i]);
                }
            }
            waiting_ = std::move(still_waiting);
        }
    }

    if (cursor_ >= targets_.size() && waiting_.empty()) {
        finish();
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (progress_ && now - last_progress_ >= std::chrono::seconds(settings_.progress_interval_seconds)) {
        last_progress_ = now;
        progress_(finished_, targets_.size());
    }
}

void WorldApplier::finish()
{
    running_ = false;
    if (task_) {
        task_->cancel();
        task_.reset();
    }
    ApplyOutcome outcome;
    outcome.status = std::move(status_);
    outcome.journal = std::move(journal_);
    outcome.duration =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started_);
    DoneFn done = std::move(done_);
    targets_.clear();
    waiting_.clear();
    data_cache_.clear();
    loaded_.clear();
    // Last, and touching nothing after it: the callback is free to start another operation.
    if (done) {
        done(std::move(outcome));
    }
}

} // namespace basic_protect
