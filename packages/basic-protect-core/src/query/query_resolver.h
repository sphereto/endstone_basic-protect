/// @file query_resolver.h
/// Turns a parsed QuerySpec (names) into a LogQuery (ids) by looking the names up. Never adds names to the table.

#pragma once

#include "logging/chunk_key.h"
#include "logging/name_table.h"
#include "query/log_query.h"
#include "query/query_parser.h"

#include <cstdint>
#include <optional>
#include <string>

namespace basic_protect {

/// What the resolver needs to know about who asked and when.
struct QueryContext {
    std::int64_t now = 0;                ///< Unix time in seconds
    std::optional<BlockPosition> origin; ///< where the sender stands; empty for the console
    std::int32_t max_radius = 100;       ///< the largest r: an admin may use
};

struct ResolvedQuery {
    LogQuery query;
    /// False when the request names something the log has never seen (an unknown player, an unknown block type), so
    /// nothing can match and the search can be skipped.
    bool can_match = true;
    std::string error; ///< empty when fine; otherwise a message fit to show the player

    [[nodiscard]] bool ok() const
    {
        return error.empty();
    }
};

[[nodiscard]] ResolvedQuery resolveQuery(const QuerySpec &spec, const NameTable &names, const QueryContext &context);

} // namespace basic_protect
