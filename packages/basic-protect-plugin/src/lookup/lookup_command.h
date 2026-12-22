/// @file lookup_command.h
/// /bp lookup <filters>: searches the log and prints the newest matches.

#pragma once

#include "logging/log_service.h"

#include <endstone/command/command_sender.h>
#include <string>
#include <vector>

namespace basic_protect {

class LookupCommand {
public:
    explicit LookupCommand(LogService &log, endstone::Server &server);

    /// `filter_words` are the words after "lookup". Always handles the command; problems are reported to the sender.
    void run(const endstone::CommandSender &sender, const std::vector<std::string> &filter_words) const;

private:
    LogService &log_;
    endstone::Server &server_;
};

} // namespace basic_protect
