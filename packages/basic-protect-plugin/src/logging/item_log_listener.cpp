#include "logging/item_log_listener.h"

#include "logging/record_support.h"

#include <endstone/actor/item.h>
#include <endstone/inventory/item_stack.h>
#include <endstone/player.h>
#include <format>

namespace basic_protect {

ItemLogListener::ItemLogListener(LogService &log) : log_(log) {}

void ItemLogListener::logItem(const endstone::Player &player, const endstone::ItemStack &stack, LogAction action)
{
    if (log_.filter().playerIgnored(player.getName())) {
        return;
    }
    LogRecord record;
    record.action = action;
    if (!setWhere(log_, record, player.getLocation())) {
        return;
    }
    record.actor = log_.intern(player.getName());
    record.new_type = log_.intern(std::format("{}", stack.getType())); // the registry formatter prints the item id
    record.amount = stack.getAmount();
    log_.record(record);
}

void ItemLogListener::onDrop(endstone::PlayerDropItemEvent &event)
{
    try {
        logItem(event.getPlayer(), event.getItem(), LogAction::ItemDrop);
    }
    catch (...) {
        log_.noteEventError();
    }
}

void ItemLogListener::onPickup(endstone::PlayerPickupItemEvent &event)
{
    try {
        logItem(event.getPlayer(), event.getItem().getItemStack(), LogAction::ItemPickup);
    }
    catch (...) {
        log_.noteEventError();
    }
}

} // namespace basic_protect
