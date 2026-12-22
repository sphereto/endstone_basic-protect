#include "logging/mob_log_listener.h"

#include "logging/cause_name.h"
#include "logging/record_support.h"

#include <endstone/actor/actor.h>
#include <endstone/actor/mob.h>
#include <endstone/damage/damage_source.h>

namespace basic_protect {

namespace {

constexpr std::string_view kPlayerType = "minecraft:player";

} // namespace

MobLogListener::MobLogListener(LogService &log) : log_(log) {}

void MobLogListener::onActorDeath(endstone::ActorDeathEvent &event)
{
    try {
        const endstone::Mob &mob = event.getActor();
        const std::string type = mob.getType();
        if (type == kPlayerType || log_.filter().mobIgnored(type)) {
            return;
        }
        const endstone::DamageSource &source = event.getDamageSource();
        // getActor() is the ultimate cause: for an arrow it is the player who shot it, not the arrow.
        const endstone::Actor *culprit = source.getActor();

        LogRecord record;
        if (culprit != nullptr && culprit->getType() == kPlayerType) {
            if (!log_.config().sources.mob_kills) {
                return;
            }
            if (log_.filter().playerIgnored(culprit->getName())) {
                return;
            }
            record.action = LogAction::MobKill;
            record.actor = log_.intern(culprit->getName());
        }
        else {
            if (!log_.config().sources.mob_deaths) {
                return;
            }
            record.action = LogAction::MobDeath;
            record.actor =
                log_.intern(causeName(culprit != nullptr ? culprit->getType() : std::string(source.getType())));
        }
        if (!setWhere(log_, record, mob.getLocation())) {
            return;
        }
        record.old_type = log_.intern(type);
        log_.record(record);
    }
    catch (...) {
        log_.noteEventError();
    }
}

void MobLogListener::onActorSpawn(endstone::ActorSpawnEvent &event)
{
    try {
        const endstone::Actor &actor = event.getActor();
        const std::string type = actor.getType();
        if (actor.asMob() == nullptr || type == kPlayerType || log_.filter().mobIgnored(type)) {
            return; // items, arrows, experience orbs and so on are not mobs
        }
        LogRecord record;
        record.action = LogAction::MobSpawn;
        if (!setWhere(log_, record, actor.getLocation())) {
            return;
        }
        record.actor = log_.intern("#spawn");
        record.new_type = log_.intern(type);
        log_.record(record);
    }
    catch (...) {
        log_.noteEventError();
    }
}

} // namespace basic_protect
