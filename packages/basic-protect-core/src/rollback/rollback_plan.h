/// @file rollback_plan.h
/// Turns the log records of a rollback or restore into the smallest set of block writes: one final change per block
/// position, sorted chunk by chunk. No Endstone dependency.
///
/// A rollback feeds records newest first and writes each block's OLD value, so the block ends as it was before the
/// oldest record. A restore feeds records oldest first and writes each block's NEW value, so it ends as the newest
/// record left it. In both cases the last record applied to a position decides, which is what the planner uses.

#pragma once

#include "logging/chunk_key.h"
#include "logging/stored_record.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace basic_protect {

enum class RollbackMode {
    Rollback, ///< undo what players did: put the old blocks back
    Restore,  ///< redo what was rolled back: put the new blocks back
};

/// One block to write, and which records it settles.
struct BlockChange {
    BlockPosition position;
    std::uint32_t type = 0;         ///< name id of the block type to write; 0 = air
    std::uint32_t state = 0;        ///< name id of the block states to write; 0 = default states
    std::uint32_t first_record = 0; ///< index into RollbackPlan::record_ids
    std::uint32_t record_count = 0;
};

struct RollbackPlan {
    std::vector<BlockChange> changes;     ///< sorted by dimension, chunk, then y, x, z
    std::vector<std::int64_t> record_ids; ///< row ids, grouped by change
    std::size_t chunk_count = 0;          ///< how many different chunks the changes touch
    std::size_t ignored = 0;              ///< records skipped because they are not block changes
};

/// `records` must already be in the order the mode needs: newest first for Rollback, oldest first for Restore (that
/// is what a LogQuery with the matching ResultOrder returns).
[[nodiscard]] RollbackPlan planRollback(const std::vector<StoredRecord> &records, RollbackMode mode);

} // namespace basic_protect
