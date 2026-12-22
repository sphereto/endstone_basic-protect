/// @file storage_worker.h
/// Runs database operations one at a time, off the main thread. Operations run in the order they were submitted, so a
/// lookup queued after a flush always sees what that flush wrote, and two operations never overlap.
///
/// An operation has two halves, because Endstone's rule is that async code must not touch the Endstone API:
///   begin()   runs on the main thread when the operation's turn comes. It collects plain data and returns the work.
///   work      runs on another thread, using only plain data.
///   finish()  runs on the main thread after the work ended, and may use the Endstone API.
///
/// Everything here is main-thread only except the work itself.

#pragma once

#include <atomic>
#include <chrono>
#include <deque>
#include <endstone/plugin/plugin.h>
#include <functional>
#include <memory>
#include <optional>

namespace basic_protect {

class StorageWorker {
public:
    struct Operation {
        /// Returns the work to run off-thread, or an empty function when there is nothing to do (finish is then
        /// skipped).
        std::function<std::function<void()>()> begin;
        std::function<void()> finish;
    };

    explicit StorageWorker(endstone::Plugin &plugin);

    void submit(Operation operation);

    /// Call regularly from a repeating task: finishes the running operation and starts the next.
    void tick();

    /// How many operations are running or waiting.
    [[nodiscard]] std::size_t pending() const;

    /// For shutdown: drops waiting operations, then waits up to `timeout` for the running one and finishes it.
    /// Returns false if it was still running when the time ran out.
    bool drain(std::chrono::milliseconds timeout);

private:
    struct Running {
        std::function<void()> finish;
        std::shared_ptr<std::atomic<bool>> done;
    };

    void startNext();
    void finishRunning();

    endstone::Plugin &plugin_;
    std::deque<Operation> queue_;
    std::optional<Running> running_;
};

} // namespace basic_protect
