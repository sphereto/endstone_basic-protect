#include "query/record_format.h"

#include <format>

namespace basic_protect {

namespace {

std::string_view verb(LogAction action)
{
    switch (action) {
    case LogAction::BlockBreak:
        return "broke";
    case LogAction::BlockPlace:
        return "placed";
    case LogAction::BlockExplode:
        return "exploded";
    case LogAction::BlockPiston:
        return "moved with a piston:";
    case LogAction::BlockNatural:
        return "changed naturally:";
    case LogAction::Interact:
        return "interacted with";
    case LogAction::ContainerChange:
        return "changed the contents of";
    case LogAction::MobSpawn:
        return "spawned";
    case LogAction::MobDeath:
        return "saw die:";
    case LogAction::MobKill:
        return "killed";
    case LogAction::ItemDrop:
        return "dropped";
    case LogAction::ItemPickup:
        return "picked up";
    case LogAction::SessionJoin:
        return "joined";
    case LogAction::SessionQuit:
        return "left";
    }
    return "did something to";
}

// What the action was about: the thing that was removed for breaks, kills and explosions, otherwise the thing that
// appeared.
std::uint32_t subjectType(const LogRecord &record)
{
    switch (record.action) {
    case LogAction::BlockBreak:
    case LogAction::BlockExplode:
    case LogAction::MobDeath:
    case LogAction::MobKill:
        return record.old_type != 0 ? record.old_type : record.new_type;
    default:
        return record.new_type != 0 ? record.new_type : record.old_type;
    }
}

} // namespace

std::string formatAge(std::int64_t seconds)
{
    if (seconds < 0) {
        seconds = 0;
    }
    if (seconds < 60) {
        return std::format("{}s", seconds);
    }
    if (seconds < 3600) {
        return std::format("{}m", seconds / 60);
    }
    if (seconds < 86400) {
        return std::format("{:.1f}h", static_cast<double>(seconds) / 3600.0);
    }
    return std::format("{:.1f}d", static_cast<double>(seconds) / 86400.0);
}

std::string describeRecord(const LogRecord &record, const NameTable &names)
{
    const std::string_view actor = names.name(record.actor);
    std::string text = std::string(actor.empty() ? "unknown" : actor);
    text += ' ';
    text += verb(record.action);
    if (record.action == LogAction::SessionJoin || record.action == LogAction::SessionQuit) {
        return text;
    }
    const std::string_view subject = names.name(subjectType(record));
    text += ' ';
    text += subject.empty() ? "air" : subject;
    if (record.amount > 1) {
        text += std::format(" x{}", record.amount);
    }
    if (const std::string_view suspect = names.name(record.suspect); !suspect.empty()) {
        text += std::format(" (nearest player, a guess: {}, {} {})", suspect, record.suspect_distance,
                            record.suspect_distance == 1 ? "block" : "blocks");
    }
    return text;
}

} // namespace basic_protect
