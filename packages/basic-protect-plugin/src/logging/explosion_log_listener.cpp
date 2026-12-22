#include "logging/explosion_log_listener.h"

#include "logging/cause_name.h"
#include "logging/record_support.h"
#include "logging/world_mapping.h"

#include <endstone/block/block.h>
#include <endstone/player.h>
#include <memory>
#include <vector>

namespace basic_protect {

namespace {

void logDestroyedBlocks(LogService &log, const std::string &cause, const std::optional<Suspect> &suspect,
                        const std::vector<std::unique_ptr<endstone::Block>> &blocks)
{
    const std::uint32_t actor = log.intern(cause);
    const std::uint32_t suspect_id = suspect ? log.intern(suspect->name) : 0;
    for (const auto &block : blocks) {
        LogRecord record;
        record.action = LogAction::BlockExplode;
        if (!setWhere(log, record, *block) || log.filter().blockIgnored(block->getType())) {
            continue;
        }
        const BlockIdentity before = identifyBlock(log, *block);
        if (before.type == 0) {
            continue; // an explosion "destroying" air is not worth a record
        }
        record.actor = actor;
        record.old_type = before.type;
        record.old_state = before.state;
        record.suspect = suspect_id;
        record.suspect_distance = suspect ? suspect->distance : 0;
        log.record(record);
    }
}

} // namespace

ExplosionLogListener::ExplosionLogListener(LogService &log, const endstone::Server &server) : log_(log), server_(server)
{
}

std::optional<Suspect> ExplosionLogListener::suspectNear(const endstone::Location &centre) const
{
    const ExperimentalConfig &experimental = log_.config().experimental;
    if (!experimental.suspect_player_for_explosions) {
        return std::nullopt;
    }
    const auto dimension = toLogDimension(centre.getDimension().getType());
    if (!dimension) {
        return std::nullopt;
    }
    std::vector<PlayerPoint> players;
    for (const endstone::Player *player : server_.getOnlinePlayers()) {
        const endstone::Location location = player->getLocation();
        if (const auto where = toLogDimension(location.getDimension().getType())) {
            players.push_back(
                PlayerPoint{player->getName(), *where, location.getX(), location.getY(), location.getZ()});
        }
    }
    auto suspect =
        nearestPlayer(players, *dimension, centre.getX(), centre.getY(), centre.getZ(), experimental.suspect_radius);
    // An ignored player is never named. The next nearest is not blamed in their place either.
    if (suspect && log_.filter().playerIgnored(suspect->name)) {
        return std::nullopt;
    }
    return suspect;
}

void ExplosionLogListener::onActorExplode(endstone::ActorExplodeEvent &event)
{
    try {
        logDestroyedBlocks(log_, causeName(event.getActor().getType()), suspectNear(event.getActor().getLocation()),
                           event.getBlockList());
    }
    catch (...) {
        log_.noteEventError();
    }
}

void ExplosionLogListener::onBlockExplode(endstone::BlockExplodeEvent &event)
{
    try {
        const endstone::Block &source = event.getBlock();
        logDestroyedBlocks(log_, causeName(source.getType()), suspectNear(source.getLocation()), event.getBlockList());
    }
    catch (...) {
        log_.noteEventError();
    }
}

} // namespace basic_protect
