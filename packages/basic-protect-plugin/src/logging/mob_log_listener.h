/// @file mob_log_listener.h
/// Logs mobs being killed and spawning. Players are never logged here (they have their own events).

#pragma once

#include "logging/log_service.h"

#include <endstone/event/actor/actor_death_event.h>
#include <endstone/event/actor/actor_spawn_event.h>

namespace basic_protect {

class MobLogListener {
public:
    explicit MobLogListener(LogService &log);

    /// A mob died. Logged as a kill when a player is behind it, otherwise as a death (if that is switched on).
    void onActorDeath(endstone::ActorDeathEvent &event);
    void onActorSpawn(endstone::ActorSpawnEvent &event);

private:
    LogService &log_;
};

} // namespace basic_protect
