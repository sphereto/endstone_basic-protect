/// @file log_action.h
/// What a log record describes (a block break, a mob kill, ...). No Endstone dependency.

#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace basic_protect {

/// The numbers are stored in the database: never renumber or reuse one, only append new actions.
enum class LogAction : std::uint8_t {
    BlockBreak = 1,
    BlockPlace = 2,
    BlockExplode = 3,
    BlockPiston = 4,
    BlockNatural = 5, ///< growth, spreading, leaves decaying, liquids
    Interact = 6,
    ContainerChange = 7, ///< experimental, off by default
    MobSpawn = 8,
    MobDeath = 9,
    MobKill = 10,
    ItemDrop = 11,
    ItemPickup = 12,
    SessionJoin = 13,
    SessionQuit = 14,
};

/// The name used in commands and messages, for example "break" or "mob-kill".
[[nodiscard]] std::string_view actionName(LogAction action);

/// Decodes a number read from the database. Returns nothing for a number no known action uses.
[[nodiscard]] std::optional<LogAction> actionFromValue(int value);

/// Parses one command word. Accepts a single action ("break") or a group: "block" (break and place), "mob", "item",
/// "session". Case-insensitive. Returns an empty list for an unknown word.
[[nodiscard]] std::vector<LogAction> parseActions(std::string_view text);

/// True for the actions that change a block.
[[nodiscard]] bool isBlockAction(LogAction action);

/// True for the actions that spawn or remove a mob.
[[nodiscard]] bool isMobAction(LogAction action);

/// True when a rollback or restore can undo or redo the action.
[[nodiscard]] bool isRollbackable(LogAction action);

} // namespace basic_protect
