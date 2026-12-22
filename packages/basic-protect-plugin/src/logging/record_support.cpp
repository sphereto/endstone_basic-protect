#include "logging/record_support.h"

#include "logging/world_mapping.h"

namespace basic_protect {

namespace {

constexpr std::string_view kAir = "minecraft:air";

} // namespace

BlockIdentity identifyBlock(LogService &log, const std::string &type, const endstone::BlockData *data)
{
    if (type == kAir) {
        return {};
    }
    BlockIdentity identity;
    identity.type = log.intern(type);
    if (data != nullptr) {
        identity.state = log.intern(encodeStates(data->getBlockStates())); // empty text gives 0
    }
    return identity;
}

BlockIdentity identifyBlock(LogService &log, const endstone::Block &block)
{
    const auto data = block.getData();
    return identifyBlock(log, block.getType(), data.get());
}

bool setWhere(const LogService &log, LogRecord &record, const endstone::Block &block)
{
    const auto dimension = toLogDimension(block.getDimension().getType());
    if (!dimension || !log.filter().dimensionLogged(*dimension)) {
        return false;
    }
    record.dimension = *dimension;
    record.x = block.getX();
    record.y = block.getY();
    record.z = block.getZ();
    record.time = unixNow();
    return true;
}

bool setWhere(const LogService &log, LogRecord &record, const endstone::Location &location)
{
    const auto dimension = toLogDimension(location.getDimension().getType());
    if (!dimension || !log.filter().dimensionLogged(*dimension)) {
        return false;
    }
    record.dimension = *dimension;
    record.x = location.getBlockX();
    record.y = location.getBlockY();
    record.z = location.getBlockZ();
    record.time = unixNow();
    return true;
}

} // namespace basic_protect
