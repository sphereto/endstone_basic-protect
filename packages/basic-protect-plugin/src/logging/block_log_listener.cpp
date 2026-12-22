#include "logging/block_log_listener.h"

#include "logging/record_support.h"
#include "logging/world_mapping.h"

#include <endstone/block/block.h>
#include <endstone/block/block_state.h>
#include <memory>
#include <string>

namespace basic_protect {

BlockLogListener::BlockLogListener(LogService &log) : log_(log) {}

void BlockLogListener::onBlockBreak(endstone::BlockBreakEvent &event)
{
    try {
        const endstone::Block &block = event.getBlock();
        LogRecord record;
        record.action = LogAction::BlockBreak;
        if (!setWhere(log_, record, block)) {
            return;
        }
        const std::string player = event.getPlayer().getName();
        if (log_.filter().playerIgnored(player) || log_.filter().blockIgnored(block.getType())) {
            return;
        }
        const BlockIdentity before = identifyBlock(log_, block);
        if (before.type == 0) {
            return; // breaking air is not worth a record
        }
        record.actor = log_.intern(player);
        record.old_type = before.type;
        record.old_state = before.state;
        log_.record(record);
    }
    catch (...) {
        log_.noteEventError();
    }
}

void BlockLogListener::onBlockPlace(endstone::BlockPlaceEvent &event)
{
    try {
        const endstone::Block &replaced = event.getBlockReplaced();
        LogRecord record;
        record.action = LogAction::BlockPlace;
        if (!setWhere(log_, record, replaced)) {
            return;
        }
        const endstone::BlockState &placed = event.getBlockPlacedState();
        const std::string player = event.getPlayer().getName();
        if (log_.filter().playerIgnored(player) || log_.filter().blockIgnored(placed.getType())) {
            return;
        }
        const BlockIdentity before = identifyBlock(log_, replaced);

        const auto placed_data = placed.getData();
        const BlockIdentity after = identifyBlock(log_, placed.getType(), placed_data.get());

        record.actor = log_.intern(player);
        record.old_type = before.type;
        record.old_state = before.state;
        record.new_type = after.type;
        record.new_state = after.state;
        log_.record(record);
    }
    catch (...) {
        log_.noteEventError();
    }
}

} // namespace basic_protect
