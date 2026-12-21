#include "query/query_resolver.h"

#include <algorithm>

namespace basic_protect {

namespace {

// Looks every name up. Unknown names are dropped; `any_found` tells whether at least one name was known.
std::vector<std::uint32_t> lookup(const std::vector<std::string> &wanted, const NameTable &names, bool ignore_case,
                                  bool &any_found)
{
    std::vector<std::uint32_t> ids;
    for (const std::string &name : wanted) {
        const auto id = ignore_case ? names.findIgnoreCase(name) : names.find(name);
        if (id && std::find(ids.begin(), ids.end(), *id) == ids.end()) {
            ids.push_back(*id);
        }
    }
    any_found = !ids.empty();
    return ids;
}

} // namespace

ResolvedQuery resolveQuery(const QuerySpec &spec, const NameTable &names, const QueryContext &context)
{
    ResolvedQuery result;
    LogQuery &query = result.query;

    if (spec.seconds_ago) {
        query.since = std::max<std::int64_t>(context.now - *spec.seconds_ago, 0);
    }
    query.actions = spec.actions;

    if (!spec.users.empty()) {
        bool found = false;
        query.actors = lookup(spec.users, names, true, found);
        result.can_match = result.can_match && found;
    }
    if (!spec.include_types.empty()) {
        bool found = false;
        query.types = lookup(spec.include_types, names, false, found);
        result.can_match = result.can_match && found;
    }
    if (!spec.exclude_types.empty()) {
        bool found = false;
        query.exclude_types = lookup(spec.exclude_types, names, false, found); // unknown excluded names exclude nothing
    }

    if (spec.radius) {
        if (!context.origin) {
            result.error = "A radius (r:) needs a position. Run the command in game, or use d: to pick a dimension.";
            return result;
        }
        if (*spec.radius > context.max_radius) {
            result.error = "The radius is limited to " + std::to_string(context.max_radius) + " blocks.";
            return result;
        }
        if (spec.dimension && *spec.dimension != context.origin->dimension) {
            result.error = "Use either r: (around you, in your dimension) or d: for another dimension, not both.";
            return result;
        }
        query.box = BlockBox::around(*context.origin, *spec.radius);
    }
    else if (spec.dimension) {
        query.dimension = spec.dimension;
    }
    return result;
}

} // namespace basic_protect
