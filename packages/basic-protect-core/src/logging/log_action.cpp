#include "logging/log_action.h"

#include "logging/ascii_lowercase.h"

#include <array>

namespace basic_protect {

namespace {

struct ActionName {
    LogAction action;
    std::string_view name;
};

constexpr auto kActionNames = std::to_array<ActionName>({
    {LogAction::BlockBreak, "break"},
    {LogAction::BlockPlace, "place"},
    {LogAction::BlockExplode, "explode"},
    {LogAction::BlockPiston, "piston"},
    {LogAction::BlockNatural, "natural"},
    {LogAction::Interact, "interact"},
    {LogAction::ContainerChange, "container"},
    {LogAction::MobSpawn, "mob-spawn"},
    {LogAction::MobDeath, "mob-death"},
    {LogAction::MobKill, "mob-kill"},
    {LogAction::ItemDrop, "drop"},
    {LogAction::ItemPickup, "pickup"},
    {LogAction::SessionJoin, "join"},
    {LogAction::SessionQuit, "quit"},
});

} // namespace

std::string_view actionName(LogAction action)
{
    for (const ActionName &entry : kActionNames) {
        if (entry.action == action) {
            return entry.name;
        }
    }
    return "unknown";
}

std::optional<LogAction> actionFromValue(int value)
{
    for (const ActionName &entry : kActionNames) {
        if (static_cast<int>(entry.action) == value) {
            return entry.action;
        }
    }
    return std::nullopt;
}

std::vector<LogAction> parseActions(std::string_view text)
{
    const std::string word = asciiLowercase(text);
    if (word == "block") {
        return {LogAction::BlockBreak, LogAction::BlockPlace};
    }
    if (word == "mob") {
        return {LogAction::MobSpawn, LogAction::MobDeath, LogAction::MobKill};
    }
    if (word == "item") {
        return {LogAction::ItemDrop, LogAction::ItemPickup};
    }
    if (word == "session") {
        return {LogAction::SessionJoin, LogAction::SessionQuit};
    }
    for (const ActionName &entry : kActionNames) {
        if (entry.name == word) {
            return {entry.action};
        }
    }
    return {};
}

bool isBlockAction(LogAction action)
{
    switch (action) {
    case LogAction::BlockBreak:
    case LogAction::BlockPlace:
    case LogAction::BlockExplode:
    case LogAction::BlockPiston:
    case LogAction::BlockNatural:
        return true;
    default:
        return false;
    }
}

bool isMobAction(LogAction action)
{
    switch (action) {
    case LogAction::MobSpawn:
    case LogAction::MobDeath:
    case LogAction::MobKill:
        return true;
    default:
        return false;
    }
}

bool isRollbackable(LogAction action)
{
    return isBlockAction(action) || isMobAction(action);
}

} // namespace basic_protect
