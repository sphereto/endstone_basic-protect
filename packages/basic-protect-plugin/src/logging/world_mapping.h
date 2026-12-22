/// @file world_mapping.h
/// Conversions between Endstone's world types and the core's plain types.

#pragma once

#include "logging/chunk_key.h"

#include <cstdint>
#include <endstone/block/block_data.h>
#include <endstone/level/dimension.h>
#include <endstone/player.h>
#include <optional>
#include <string>

namespace basic_protect {

/// Nothing for custom dimensions: only the overworld, nether and end are logged.
[[nodiscard]] std::optional<Dimension> toLogDimension(endstone::Dimension::Type type);

/// The canonical text for a block's states (see block_states.h).
[[nodiscard]] std::string encodeStates(const endstone::BlockStates &states);

/// Where a player stands, as a block position. Nothing when they are in a custom dimension.
[[nodiscard]] std::optional<BlockPosition> positionOf(const endstone::Player &player);

/// Current Unix time in seconds.
[[nodiscard]] std::int64_t unixNow();

} // namespace basic_protect
