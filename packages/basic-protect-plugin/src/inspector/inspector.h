/// @file inspector.h
/// Inspect mode (/bp inspect): while on, clicking a block shows its history instead of breaking or placing, like
/// CoreProtect's inspector. Left-click inspects the block you hit; right-click inspects the spot next to it.

#pragma once

#include "logging/log_service.h"

#include <chrono>
#include <endstone/event/block/block_break_event.h>
#include <endstone/event/block/block_place_event.h>
#include <endstone/event/player/player_interact_event.h>
#include <endstone/event/player/player_quit_event.h>
#include <endstone/player.h>
#include <endstone/server.h>
#include <endstone/util/uuid.h>
#include <unordered_map>
#include <unordered_set>

namespace basic_protect {

class Inspector {
public:
    Inspector(LogService &log, endstone::Server &server);

    /// Turns inspect mode on or off for a player. Returns the new state.
    bool toggle(const endstone::Player &player);

    void onInteract(endstone::PlayerInteractEvent &event);
    void onBlockBreak(endstone::BlockBreakEvent &event);
    void onBlockPlace(endstone::BlockPlaceEvent &event);
    void onQuit(endstone::PlayerQuitEvent &event);

private:
    [[nodiscard]] bool isInspecting(const endstone::Player &player) const;
    void inspect(const endstone::Player &player, const endstone::Block &block);

    LogService &log_;
    endstone::Server &server_;
    std::unordered_set<endstone::UUID> inspecting_;
    // One click can raise several events; this keeps a player from getting the same answer twice.
    std::unordered_map<endstone::UUID, std::chrono::steady_clock::time_point> last_inspect_;
};

} // namespace basic_protect
