/// @file query_parser.h
/// Parses the filter words of a lookup or rollback command, for example:
///   u:Steve,"Alex Smith" t:3d2h r:20 a:break i:stone,dirt e:tnt d:nether
///
///   u:  players or causes ("#tnt"), comma separated; put names with spaces in quotes
///   t:  how far back to look, e.g. 3d2h30m
///   r:  radius in blocks around the sender
///   a:  actions (break, place, ..., or the groups block, mob, item, session)
///   i:  block, mob or item types to include; "stone" means "minecraft:stone"
///   e:  types to exclude
///   d:  dimension (overworld, nether, end)

#pragma once

#include "logging/chunk_key.h"
#include "logging/log_action.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace basic_protect {

/// What the player typed, checked for syntax but not yet matched against the log.
struct QuerySpec {
    std::vector<std::string> users;
    std::vector<LogAction> actions;
    std::vector<std::string> include_types; ///< lowercase, with a namespace ("minecraft:stone")
    std::vector<std::string> exclude_types;
    std::optional<std::int64_t> seconds_ago;
    std::optional<std::int32_t> radius;
    std::optional<Dimension> dimension;
};

struct ParseResult {
    QuerySpec spec;
    std::string error; ///< empty when parsing worked; otherwise a message fit to show the player

    [[nodiscard]] bool ok() const
    {
        return error.empty();
    }
};

[[nodiscard]] ParseResult parseQuery(std::string_view text);

/// "overworld", "nether", "end" or "the_end", optionally with a "minecraft:" prefix.
[[nodiscard]] std::optional<Dimension> parseDimension(std::string_view text);

} // namespace basic_protect
