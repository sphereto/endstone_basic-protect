/// @file rollback_command.h
/// /bp rollback, /bp restore, /bp confirm and /bp undo.
///
/// Flow: parse the filters, fetch the matching log entries and plan the block writes off-thread, ask for /bp confirm
/// when the operation is big, write the blocks a few per tick (WorldApplier), then mark the entries as rolled back
/// (or active again). Only one operation runs at a time. Everything here is main-thread only.

#pragma once

#include "logging/log_service.h"
#include "rollback/rollback_plan.h"
#include "rollback/world_applier.h"

#include <chrono>
#include <endstone/command/command_sender.h>
#include <endstone/plugin/plugin.h>
#include <endstone/util/uuid.h>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace basic_protect {

class ReplyTarget;

class RollbackCommand {
public:
    RollbackCommand(endstone::Plugin &plugin, LogService &log);
    ~RollbackCommand();

    /// `filter_words` are the words after "rollback" or "restore".
    void run(const endstone::CommandSender &sender, RollbackMode mode, const std::vector<std::string> &filter_words);
    void confirm(const endstone::CommandSender &sender);
    void undo(const endstone::CommandSender &sender);

private:
    // Who is asking: a player's UUID, or nothing for the console. Confirmations and undo belong to one requester.
    using Requester = std::optional<endstone::UUID>;

    struct PlanOutcome; // what the off-thread search found
    struct PendingOperation {
        RollbackMode mode = RollbackMode::Rollback;
        std::shared_ptr<RollbackPlan> plan;
        std::string description;
        std::chrono::steady_clock::time_point expires;
    };
    struct LastOperation {
        RollbackMode mode = RollbackMode::Rollback;
        std::vector<JournalEntry> journal;        // what the blocks were before, to put them back
        std::vector<std::int64_t> marked_records; // the log entries that were flagged
    };

    [[nodiscard]] static Requester requesterOf(const endstone::CommandSender &sender);
    [[nodiscard]] bool busy() const;
    void onPlanned(const std::shared_ptr<PlanOutcome> &outcome, RollbackMode mode, const ReplyTarget &reply,
                   const Requester &requester, const std::string &description, const std::string &who);
    void begin(PendingOperation operation, const ReplyTarget &reply, const Requester &requester,
               const std::string &who);
    void onApplied(ApplyOutcome outcome, const std::shared_ptr<RollbackPlan> &plan, RollbackMode mode,
                   const ReplyTarget &reply, const Requester &requester, const std::string &description,
                   const std::string &who);
    void onUndone(ApplyOutcome outcome, LastOperation operation, const ReplyTarget &reply, const Requester &requester);
    void markRecords(std::vector<std::int64_t> ids, bool rolled_back, const ReplyTarget &reply);

    endstone::Plugin &plugin_;
    LogService &log_;
    WorldApplier applier_;
    bool planning_ = false;
    std::map<Requester, PendingOperation> pending_;
    std::map<Requester, LastOperation> last_;
};

} // namespace basic_protect
