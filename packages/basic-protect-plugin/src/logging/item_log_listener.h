/// @file item_log_listener.h
/// Logs players dropping and picking up items, with the item type and how many.

#pragma once

#include "logging/log_service.h"

#include <endstone/event/player/player_drop_item_event.h>
#include <endstone/event/player/player_pickup_item_event.h>

namespace basic_protect {

class ItemLogListener {
public:
    explicit ItemLogListener(LogService &log);

    void onDrop(endstone::PlayerDropItemEvent &event);
    void onPickup(endstone::PlayerPickupItemEvent &event);

private:
    void logItem(const endstone::Player &player, const endstone::ItemStack &stack, LogAction action);

    LogService &log_;
};

} // namespace basic_protect
