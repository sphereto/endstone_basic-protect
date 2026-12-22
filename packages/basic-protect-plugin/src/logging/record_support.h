/// @file record_support.h
/// Helpers the log listeners share: reading a block's identity, and filling in where and when a record happened.

#pragma once

#include "logging/log_record.h"
#include "logging/log_service.h"

#include <cstdint>
#include <endstone/block/block.h>
#include <endstone/block/block_data.h>
#include <endstone/level/location.h>
#include <string>

namespace basic_protect {

/// A block as two name ids. Air is the type 0, so "nothing was here" and "air" look the same.
struct BlockIdentity {
    std::uint32_t type = 0;
    std::uint32_t state = 0; ///< 0 when the block has no states
};

/// Reads the block's current type and states. `data` may be null.
[[nodiscard]] BlockIdentity identifyBlock(LogService &log, const std::string &type, const endstone::BlockData *data);
[[nodiscard]] BlockIdentity identifyBlock(LogService &log, const endstone::Block &block);

/// Sets the time, dimension and coordinates of the record. Returns false for a dimension that is not logged (a custom
/// dimension, or one left out in the config).
[[nodiscard]] bool setWhere(const LogService &log, LogRecord &record, const endstone::Block &block);
[[nodiscard]] bool setWhere(const LogService &log, LogRecord &record, const endstone::Location &location);

} // namespace basic_protect
