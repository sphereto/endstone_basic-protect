/// @file session_log_listener.h
/// Logs players joining and leaving, with where they were.

#pragma once

#include "logging/log_service.h"

#include <endstone/event/player/player_join_event.h>
#include <endstone/event/player/player_quit_event.h>

namespace basic_protect {

class SessionLogListener {
public:
    explicit SessionLogListener(LogService &log);

    void onJoin(endstone::PlayerJoinEvent &event);
    void onQuit(endstone::PlayerQuitEvent &event);

private:
    void logSession(const endstone::Player &player, LogAction action);

    LogService &log_;
};

} // namespace basic_protect
