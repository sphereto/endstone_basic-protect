#include "logging/session_log_listener.h"

#include "logging/record_support.h"

#include <endstone/player.h>

namespace basic_protect {

SessionLogListener::SessionLogListener(LogService &log) : log_(log) {}

void SessionLogListener::logSession(const endstone::Player &player, LogAction action)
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
    log_.record(record);
}

void SessionLogListener::onJoin(endstone::PlayerJoinEvent &event)
{
    try {
        logSession(event.getPlayer(), LogAction::SessionJoin);
    }
    catch (...) {
        log_.noteEventError();
    }
}

void SessionLogListener::onQuit(endstone::PlayerQuitEvent &event)
{
    try {
        logSession(event.getPlayer(), LogAction::SessionQuit);
    }
    catch (...) {
        log_.noteEventError();
    }
}

} // namespace basic_protect
