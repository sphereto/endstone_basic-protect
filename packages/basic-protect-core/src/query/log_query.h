/// @file log_query.h
/// A search over the log, with names already turned into ids. Built by resolveQuery, run by LogStore.

#pragma once

#include "logging/chunk_key.h"
#include "logging/log_action.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace basic_protect {

enum class RolledBackFilter {
    Any,
    OnlyActive,     ///< records that have not been rolled back (what a rollback acts on)
    OnlyRolledBack, ///< records that were rolled back (what a restore acts on)
};

enum class ResultOrder {
    NewestFirst, ///< for lookups, and for rollbacks (undo the newest change first)
    OldestFirst, ///< for restores (redo the oldest change first)
};

/// Every field that is empty or unset means "no restriction".
struct LogQuery {
    std::int64_t since = 0;                   ///< only records at or after this Unix time; 0 = no limit
    std::vector<std::uint32_t> actors;        ///< any of these name ids
    std::vector<LogAction> actions;           ///< any of these actions
    std::vector<std::uint32_t> types;         ///< the old or new type is any of these
    std::vector<std::uint32_t> exclude_types; ///< neither the old nor the new type is any of these
    std::optional<BlockBox> box;              ///< inside this cuboid (also fixes the dimension)
    std::optional<Dimension> dimension;       ///< in this dimension, when there is no box
    RolledBackFilter rolled_back = RolledBackFilter::Any;
    ResultOrder order = ResultOrder::NewestFirst;
    std::size_t limit = 0; ///< 0 = no limit
};

} // namespace basic_protect
