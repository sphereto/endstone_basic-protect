/// @file log_record.h
/// One logged event, as plain data. Names (players, block types, ...) are small integer ids from the NameTable, so a
/// record is cheap to create inside an event handler and cheap to store.

#pragma once

#include "logging/chunk_key.h"
#include "logging/log_action.h"

#include <cstdint>

namespace basic_protect {

struct LogRecord {
    std::int64_t time = 0;       ///< Unix time in seconds.
    std::uint32_t actor = 0;     ///< Name id of the player or cause ("#tnt"); 0 = unknown.
    std::uint32_t old_type = 0;  ///< Name id of what was there before: block, mob or item type; 0 = nothing.
    std::uint32_t old_state = 0; ///< Name id of the block states before ("facing=north,..."); 0 = none.
    std::uint32_t new_type = 0;  ///< Name id of what is there now; 0 = nothing.
    std::uint32_t new_state = 0; ///< Name id of the block states now; 0 = none.
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t z = 0;
    /// Experimental: name id of the player guessed to be behind an explosion; 0 = no guess.
    std::uint32_t suspect = 0;
    std::int32_t suspect_distance = 0; ///< how far that player was, in blocks
    std::int32_t amount = 0;           ///< Item count for drops and pickups; 0 otherwise.
    LogAction action = LogAction::BlockBreak;
    Dimension dimension = Dimension::Overworld;
};

} // namespace basic_protect
