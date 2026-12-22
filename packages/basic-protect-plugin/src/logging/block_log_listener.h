/// @file block_log_listener.h
/// Turns block break and place events into log records.

#pragma once

#include "logging/log_service.h"

#include <endstone/event/block/block_break_event.h>
#include <endstone/event/block/block_place_event.h>

namespace basic_protect {

class BlockLogListener {
public:
    explicit BlockLogListener(LogService &log);

    void onBlockBreak(endstone::BlockBreakEvent &event);
    void onBlockPlace(endstone::BlockPlaceEvent &event);

private:
    LogService &log_;
};

} // namespace basic_protect
