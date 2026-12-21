/// @file chunk_buffer.h
/// The in-memory write buffer, bucketed by chunk. Event handlers push records here (cheap, no I/O); a periodic flush
/// takes everything and writes it to the database from another thread. Because records stay grouped by chunk, the
/// inspector can see events that are not in the database yet, and a flush hands over data that is already
/// chunk-ordered.
///
/// Not thread-safe: use it from the main thread only. The flush hands the taken records to the async task.

#pragma once

#include "logging/chunk_key.h"
#include "logging/log_record.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace basic_protect {

class ChunkBuffer {
public:
    /// `max_records` bounds memory if the database falls behind: when the buffer is full, new records are dropped
    /// and counted instead of growing without limit.
    explicit ChunkBuffer(std::size_t max_records);

    /// Returns false (and counts a drop) when the buffer is full.
    bool push(const LogRecord &record);

    /// Removes and returns every buffered record, grouped by chunk, oldest first inside each chunk.
    [[nodiscard]] std::vector<LogRecord> takeAll();

    /// Returns records from a failed flush to the buffer, ahead of anything newer in the same chunk. Ignores the
    /// size limit: these records were already accepted.
    void putBack(std::vector<LogRecord> records);

    /// Buffered records inside the box, oldest first. Visits only the chunks the box touches.
    [[nodiscard]] std::vector<LogRecord> pendingIn(const BlockBox &box) const;

    [[nodiscard]] std::size_t size() const
    {
        return size_;
    }
    [[nodiscard]] std::size_t chunkCount() const
    {
        return chunks_.size();
    }
    /// How many records were dropped because the buffer was full, since the plugin started.
    [[nodiscard]] std::uint64_t dropped() const
    {
        return dropped_;
    }

private:
    std::unordered_map<ChunkKey, std::vector<LogRecord>, ChunkKeyHash> chunks_;
    std::size_t max_records_;
    std::size_t size_ = 0;
    std::uint64_t dropped_ = 0;
};

} // namespace basic_protect
