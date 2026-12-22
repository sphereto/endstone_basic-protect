#include "lookup/lookup_report.h"

#include "logging/world_mapping.h"
#include "query/record_format.h"

#include <endstone/color_format.h>
#include <endstone/command/console_command_sender.h>
#include <endstone/player.h>
#include <format>

namespace basic_protect {

ReplyTarget ReplyTarget::to(const endstone::CommandSender &sender)
{
    ReplyTarget target;
    if (const endstone::Player *player = sender.asPlayer()) {
        target.player_ = player->getUniqueId();
    }
    return target;
}

void ReplyTarget::send(endstone::Server &server, const std::vector<std::string> &lines) const
{
    const endstone::CommandSender *recipient = nullptr;
    if (player_) {
        recipient = server.getPlayer(*player_);
    }
    else {
        recipient = &server.getCommandSender();
    }
    if (recipient == nullptr) {
        return; // the player left while the database was working
    }
    for (const std::string &line : lines) {
        recipient->sendMessage(line);
    }
}

std::vector<std::string> buildReport(const ReportOptions &options, const QueryOutcome &outcome, const NameTable &names,
                                     std::int64_t now)
{
    using endstone::ColorFormat;
    std::vector<std::string> lines;
    lines.push_back(ColorFormat::DarkAqua + "BasicProtect" + ColorFormat::Gray + " | " + options.title);

    if (!outcome.error.empty()) {
        lines.push_back(ColorFormat::Red + "The search failed: " + outcome.error);
        return lines;
    }
    if (outcome.records.empty()) {
        lines.push_back(ColorFormat::Gray + "No results.");
        return lines;
    }
    for (const StoredRecord &stored : outcome.records) {
        const LogRecord &record = stored.record;
        std::string line = ColorFormat::Gray + formatAge(now - record.time) + " ago " + ColorFormat::White +
                           describeRecord(record, names);
        if (options.show_position) {
            line += ColorFormat::DarkGray +
                    std::format(" ({}, {}, {} {})", record.x, record.y, record.z, dimensionName(record.dimension));
        }
        if (stored.rolled_back) {
            line += ColorFormat::Red + " [rolled back]";
        }
        lines.push_back(std::move(line));
    }
    if (outcome.total > static_cast<std::int64_t>(outcome.records.size())) {
        lines.push_back(ColorFormat::Gray +
                        std::format("Showing the newest {} of {} results.", outcome.records.size(), outcome.total));
    }
    return lines;
}

} // namespace basic_protect
