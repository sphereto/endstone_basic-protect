/// @file explosion_log_listener.h
/// Logs the blocks destroyed by explosions. The cause is the exploding thing ("#tnt", "#creeper"): the API does not
/// say which player lit a TNT block or provoked a creeper.

#pragma once

#include "logging/explosion_suspect.h"
#include "logging/log_service.h"

#include <endstone/event/actor/actor_explode_event.h>
#include <endstone/event/block/block_explode_event.h>
#include <endstone/level/location.h>
#include <endstone/server.h>
#include <optional>

namespace basic_protect {

class ExplosionLogListener {
public:
    ExplosionLogListener(LogService &log, const endstone::Server &server);

    void onActorExplode(endstone::ActorExplodeEvent &event);
    void onBlockExplode(endstone::BlockExplodeEvent &event);

private:
    /// The experimental guess (off by default): the player nearest to the blast, or an empty guess.
    [[nodiscard]] std::optional<Suspect> suspectNear(const endstone::Location &centre) const;

    LogService &log_;
    const endstone::Server &server_;
};

} // namespace basic_protect
