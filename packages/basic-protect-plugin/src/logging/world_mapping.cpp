#include "logging/world_mapping.h"

#include "logging/block_states.h"

#include <chrono>
#include <endstone/level/location.h>
#include <variant>

namespace basic_protect {

std::optional<Dimension> toLogDimension(endstone::Dimension::Type type)
{
    switch (type) {
    case endstone::Dimension::Type::Overworld:
        return Dimension::Overworld;
    case endstone::Dimension::Type::Nether:
        return Dimension::Nether;
    case endstone::Dimension::Type::TheEnd:
        return Dimension::End;
    default:
        return std::nullopt;
    }
}

std::string encodeStates(const endstone::BlockStates &states)
{
    std::vector<BlockStateValue> converted;
    converted.reserve(states.size());
    for (const auto &[name, value] : states) {
        converted.push_back(BlockStateValue{name, std::visit(
                                                      [](const auto &alternative) {
                                                          return std::variant<bool, std::string, int>(alternative);
                                                      },
                                                      value)});
    }
    return encodeBlockStates(std::move(converted));
}

std::optional<BlockPosition> positionOf(const endstone::Player &player)
{
    const endstone::Location location = player.getLocation();
    const auto dimension = toLogDimension(location.getDimension().getType());
    if (!dimension) {
        return std::nullopt;
    }
    return BlockPosition{*dimension, location.getBlockX(), location.getBlockY(), location.getBlockZ()};
}

std::int64_t unixNow()
{
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

} // namespace basic_protect
