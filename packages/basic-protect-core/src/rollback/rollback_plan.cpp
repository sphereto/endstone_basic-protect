#include "rollback/rollback_plan.h"

#include <algorithm>
#include <tuple>

namespace basic_protect {

namespace {

// Chunk first, so changes in the same chunk are neighbours; the exact position then groups records of one block.
using SortKey = std::tuple<int, std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t>;

SortKey sortKey(const LogRecord &record)
{
    const ChunkKey chunk = ChunkKey::fromBlock(record.dimension, record.x, record.z);
    return {static_cast<int>(record.dimension), chunk.chunk_x, chunk.chunk_z, record.y, record.x, record.z};
}

bool samePosition(const LogRecord &a, const LogRecord &b)
{
    return a.dimension == b.dimension && a.x == b.x && a.y == b.y && a.z == b.z;
}

} // namespace

RollbackPlan planRollback(const std::vector<StoredRecord> &records, RollbackMode mode)
{
    RollbackPlan plan;
    std::vector<std::uint32_t> order;
    order.reserve(records.size());
    for (std::size_t i = 0; i < records.size(); ++i) {
        if (isBlockAction(records[i].record.action)) {
            order.push_back(static_cast<std::uint32_t>(i));
        }
        else {
            ++plan.ignored;
        }
    }
    // A stable sort keeps the incoming order among records of the same block, and that order decides the result.
    std::stable_sort(order.begin(), order.end(), [&records](std::uint32_t a, std::uint32_t b) {
        return sortKey(records[a].record) < sortKey(records[b].record);
    });

    plan.record_ids.reserve(order.size());
    std::size_t group_start = 0;
    while (group_start < order.size()) {
        const LogRecord &first = records[order[group_start]].record;
        std::size_t group_end = group_start + 1;
        while (group_end < order.size() && samePosition(first, records[order[group_end]].record)) {
            ++group_end;
        }
        const LogRecord &deciding = records[order[group_end - 1]].record;

        BlockChange change;
        change.position = BlockPosition{first.dimension, first.x, first.y, first.z};
        change.type = mode == RollbackMode::Rollback ? deciding.old_type : deciding.new_type;
        change.state = mode == RollbackMode::Rollback ? deciding.old_state : deciding.new_state;
        change.first_record = static_cast<std::uint32_t>(plan.record_ids.size());
        change.record_count = static_cast<std::uint32_t>(group_end - group_start);
        for (std::size_t i = group_start; i < group_end; ++i) {
            plan.record_ids.push_back(records[order[i]].id);
        }
        if (plan.changes.empty() ||
            ChunkKey::fromBlock(plan.changes.back().position.dimension, plan.changes.back().position.x,
                                plan.changes.back().position.z) !=
                ChunkKey::fromBlock(change.position.dimension, change.position.x, change.position.z)) {
            ++plan.chunk_count;
        }
        plan.changes.push_back(change);
        group_start = group_end;
    }
    return plan;
}

} // namespace basic_protect
