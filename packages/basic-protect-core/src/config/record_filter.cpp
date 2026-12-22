#include "config/record_filter.h"

#include "logging/ascii_lowercase.h"

namespace basic_protect {

RecordFilter::RecordFilter(const FilterConfig &config)
    : players_(config.ignore_players.begin(), config.ignore_players.end()),
      blocks_(config.ignore_blocks.begin(), config.ignore_blocks.end()),
      mobs_(config.ignore_mobs.begin(), config.ignore_mobs.end())
{
    for (const Dimension dimension : config.dimensions) {
        dimensions_[static_cast<std::size_t>(dimension)] = true;
    }
}

bool RecordFilter::dimensionLogged(Dimension dimension) const
{
    return dimensions_[static_cast<std::size_t>(dimension)];
}

bool RecordFilter::playerIgnored(std::string_view name) const
{
    return !players_.empty() && players_.contains(asciiLowercase(name));
}

bool RecordFilter::blockIgnored(std::string_view type) const
{
    return blocks_.contains(type);
}

bool RecordFilter::mobIgnored(std::string_view type) const
{
    return mobs_.contains(type);
}

} // namespace basic_protect
