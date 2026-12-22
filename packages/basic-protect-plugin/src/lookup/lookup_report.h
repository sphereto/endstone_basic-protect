/// @file lookup_report.h
/// Sending query results back to whoever asked, once the database answered. Used by /bp lookup and the inspector.

#pragma once

#include "logging/log_service.h"

#include <endstone/command/command_sender.h>
#include <endstone/server.h>
#include <endstone/util/uuid.h>
#include <optional>
#include <string>
#include <vector>

namespace basic_protect {

/// Who gets the answer. Remembers a player by UUID, not by pointer: the player may leave before the answer is ready.
class ReplyTarget {
public:
    /// A player sender, or the console for anything else.
    [[nodiscard]] static ReplyTarget to(const endstone::CommandSender &sender);

    /// Sends the lines if the recipient is still there. Main thread only.
    void send(endstone::Server &server, const std::vector<std::string> &lines) const;

private:
    std::optional<endstone::UUID> player_; // empty means the console
};

struct ReportOptions {
    std::string title;
    bool show_position = true; ///< the inspector already says where, so it turns this off
};

/// Builds the chat lines for a query result: a title, one line per record (newest first), and a footer when the
/// result was cut short.
[[nodiscard]] std::vector<std::string> buildReport(const ReportOptions &options, const QueryOutcome &outcome,
                                                   const NameTable &names, std::int64_t now);

} // namespace basic_protect
