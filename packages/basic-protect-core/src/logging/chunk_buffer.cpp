#include "logging/chunk_buffer.h"

#include <algorithm>
#include <iterator>

namespace basic_protect {

ChunkBuffer::ChunkBuffer(std::size_t max_records) : max_records_(max_records) {}

bool ChunkBuffer::push(const LogRecord &record)
{
    if (size_ >= max_records_) {
        ++dropped_;
        return false;
    }
    chunks_[ChunkKey::fromBlock(record.dimension, record.x, record.z)].push_back(record);
    ++size_;
    return true;
}

std::vector<LogRecord> ChunkBuffer::takeAll()
{
    std::vector<LogRecord> all;
    all.reserve(size_);
    for (auto &[key, records] : chunks_) {
        all.insert(all.end(), records.begin(), records.end());
    }
    chunks_.clear();
    size_ = 0;
    return all;
}

void ChunkBuffer::putBack(std::vector<LogRecord> records)
{
    // Group first, so each chunk's old records go in front of its newer ones in one insert.
    std::unordered_map<ChunkKey, std::vector<LogRecord>, ChunkKeyHash> grouped;
    for (const LogRecord &record : records) {
        grouped[ChunkKey::fromBlock(record.dimension, record.x, record.z)].push_back(record);
    }
    for (auto &[key, returned] : grouped) {
        std::vector<LogRecord> &target = chunks_[key];
        target.insert(target.begin(), std::make_move_iterator(returned.begin()),
                      std::make_move_iterator(returned.end()));
    }
    size_ += records.size();
}

std::vector<LogRecord> ChunkBuffer::pendingIn(const BlockBox &box) const
{
    std::vector<LogRecord> found;
    const auto collect = [&](const std::vector<LogRecord> &records) {
        for (const LogRecord &record : records) {
            if (record.dimension == box.dimension && box.contains(record.x, record.y, record.z)) {
                found.push_back(record);
            }
        }
    };

    if (box.chunkCount() > chunks_.size()) {
        // A big box touches more chunks than the buffer holds: scan the buffer instead of the box.
        for (const auto &[key, records] : chunks_) {
            if (key.dimension == box.dimension) {
                collect(records);
            }
        }
    }
    else {
        for (std::int64_t chunk_x = box.min_x >> 4; chunk_x <= (box.max_x >> 4); ++chunk_x) {
            for (std::int64_t chunk_z = box.min_z >> 4; chunk_z <= (box.max_z >> 4); ++chunk_z) {
                const auto bucket = chunks_.find(
                    ChunkKey{box.dimension, static_cast<std::int32_t>(chunk_x), static_cast<std::int32_t>(chunk_z)});
                if (bucket != chunks_.end()) {
                    collect(bucket->second);
                }
            }
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const LogRecord &a, const LogRecord &b) {
        return a.time < b.time;
    });
    return found;
}

} // namespace basic_protect
