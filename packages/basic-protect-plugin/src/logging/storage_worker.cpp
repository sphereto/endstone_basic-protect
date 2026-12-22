#include "logging/storage_worker.h"

#include <endstone/logger.h>
#include <endstone/scheduler/scheduler.h>
#include <endstone/server.h>
#include <exception>
#include <thread>

namespace basic_protect {

StorageWorker::StorageWorker(endstone::Plugin &plugin) : plugin_(plugin) {}

void StorageWorker::submit(Operation operation)
{
    queue_.push_back(std::move(operation));
}

std::size_t StorageWorker::pending() const
{
    return queue_.size() + (running_ ? 1 : 0);
}

void StorageWorker::tick()
{
    if (running_ && running_->done->load()) {
        finishRunning();
    }
    if (!running_) {
        startNext();
    }
}

void StorageWorker::startNext()
{
    while (!running_ && !queue_.empty()) {
        Operation operation = std::move(queue_.front());
        queue_.pop_front();

        std::function<void()> work;
        try {
            work = operation.begin();
        }
        catch (const std::exception &error) {
            plugin_.getLogger().error("A log operation could not start: {}", error.what());
            continue;
        }
        if (!work) {
            continue;
        }

        auto done = std::make_shared<std::atomic<bool>>(false);
        running_ = Running{std::move(operation.finish), done};
        plugin_.getServer().getScheduler().runTaskAsync(plugin_, [work = std::move(work), done]() {
            // Nothing may escape from an async task, and `done` must always be set or the queue would stall.
            try {
                work();
            }
            catch (...) {
            }
            done->store(true);
        });
    }
}

void StorageWorker::finishRunning()
{
    Running finished = std::move(*running_);
    running_.reset();
    try {
        finished.finish();
    }
    catch (const std::exception &error) {
        plugin_.getLogger().error("A log operation failed to finish: {}", error.what());
    }
}

bool StorageWorker::drain(std::chrono::milliseconds timeout)
{
    queue_.clear();
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (running_ && !running_->done->load()) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (running_) {
        finishRunning();
    }
    return true;
}

} // namespace basic_protect
