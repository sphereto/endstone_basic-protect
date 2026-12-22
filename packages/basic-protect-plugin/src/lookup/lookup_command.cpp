#include "lookup/lookup_command.h"

#include "logging/world_mapping.h"
#include "lookup/lookup_report.h"
#include "query/query_parser.h"
#include "query/query_resolver.h"

#include <endstone/color_format.h>
#include <endstone/player.h>

namespace basic_protect {

namespace {

std::string join(const std::vector<std::string> &words)
{
    std::string text;
    for (const std::string &word : words) {
        if (!text.empty()) {
            text.push_back(' ');
        }
        text += word;
    }
    return text;
}

} // namespace

LookupCommand::LookupCommand(LogService &log, endstone::Server &server) : log_(log), server_(server) {}

void LookupCommand::run(const endstone::CommandSender &sender, const std::vector<std::string> &filter_words) const
{
    // The server splits the command line at spaces, so a quoted name like "Steve Smith" arrives in pieces. Joining the
    // words restores the text exactly as typed (repeated spaces aside).
    const ParseResult parsed = parseQuery(join(filter_words));
    if (!parsed.ok()) {
        sender.sendErrorMessage(parsed.error);
        return;
    }
    if (parsed.spec.users.empty() && !parsed.spec.radius) {
        sender.sendErrorMessage(
            "Add who (u:Steve) or where (r:20) to the search, for example: /bp lookup u:Steve t:1h");
        return;
    }

    QueryContext context;
    context.now = unixNow();
    context.max_radius = log_.config().lookup.max_radius;
    if (const endstone::Player *player = sender.asPlayer()) {
        context.origin = positionOf(*player);
    }
    const ResolvedQuery resolved = resolveQuery(parsed.spec, log_.names(), context);
    if (!resolved.ok()) {
        sender.sendErrorMessage(resolved.error);
        return;
    }
    if (!resolved.can_match) {
        sender.sendMessage(endstone::ColorFormat::Gray + "No results.");
        return;
    }

    QueryRequest request;
    request.query = resolved.query;
    request.query.limit = log_.config().lookup.rows_shown;
    request.query.order = ResultOrder::NewestFirst;

    sender.sendMessage(endstone::ColorFormat::Gray + "Searching...");
    log_.runQuery(std::move(request),
                  [this, target = ReplyTarget::to(sender), now = context.now](QueryOutcome outcome) {
                      ReportOptions options;
                      options.title = "Lookup";
                      target.send(server_, buildReport(options, outcome, log_.names(), now));
                  });
}

} // namespace basic_protect
