#include "rollback/rollback_command.h"

#include "logging/world_mapping.h"
#include "lookup/lookup_report.h"
#include "query/query_parser.h"
#include "query/query_resolver.h"

#include <algorithm>
#include <endstone/color_format.h>
#include <endstone/logger.h>
#include <endstone/player.h>
#include <endstone/server.h>
#include <format>

namespace basic_protect {

using endstone::ColorFormat;

struct RollbackCommand::PlanOutcome {
    RollbackPlan plan;
    bool too_many = false;
    std::string error;
};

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

std::string verbPast(RollbackMode mode)
{
    return mode == RollbackMode::Rollback ? "Rolled back" : "Restored";
}

std::string seconds(std::chrono::milliseconds duration)
{
    return std::format("{:.1f}", static_cast<double>(duration.count()) / 1000.0);
}

} // namespace

RollbackCommand::RollbackCommand(endstone::Plugin &plugin, LogService &log)
    : plugin_(plugin), log_(log), applier_(plugin, log)
{
}

RollbackCommand::~RollbackCommand() = default;

RollbackCommand::Requester RollbackCommand::requesterOf(const endstone::CommandSender &sender)
{
    const endstone::Player *player = sender.asPlayer();
    return player != nullptr ? Requester(player->getUniqueId()) : Requester();
}

bool RollbackCommand::busy() const
{
    return planning_ || applier_.running();
}

void RollbackCommand::run(const endstone::CommandSender &sender, RollbackMode mode,
                          const std::vector<std::string> &filter_words)
{
    if (busy()) {
        sender.sendErrorMessage("Another rollback, restore or undo is still running. Wait for it to finish.");
        return;
    }
    const std::string description = join(filter_words);
    const ParseResult parsed = parseQuery(description);
    if (!parsed.ok()) {
        sender.sendErrorMessage(parsed.error);
        return;
    }
    // Both limits keep an admin from rolling back the whole log by accident.
    if (!parsed.spec.seconds_ago) {
        sender.sendErrorMessage("Say how far back to go with t:, for example: /bp rollback u:Steve t:1h");
        return;
    }
    if (parsed.spec.users.empty() && !parsed.spec.radius) {
        sender.sendErrorMessage("Say whose changes (u:Steve) or where (r:20) to roll back, together with t:.");
        return;
    }

    QueryContext context;
    context.now = unixNow();
    context.max_radius = log_.config().lookup.max_radius;
    if (const endstone::Player *player = sender.asPlayer()) {
        context.origin = positionOf(*player);
    }
    ResolvedQuery resolved = resolveQuery(parsed.spec, log_.names(), context);
    if (!resolved.ok()) {
        sender.sendErrorMessage(resolved.error);
        return;
    }
    if (!resolved.can_match) {
        sender.sendMessage(ColorFormat::Gray + "Nothing to " +
                           (mode == RollbackMode::Rollback ? "roll back." : "restore."));
        return;
    }

    LogQuery query = std::move(resolved.query);
    if (query.actions.empty()) {
        query.actions = {LogAction::BlockBreak, LogAction::BlockPlace, LogAction::BlockExplode, LogAction::BlockPiston,
                         LogAction::BlockNatural};
    }
    else {
        std::erase_if(query.actions, [](LogAction action) {
            return !isBlockAction(action);
        });
        if (query.actions.empty()) {
            sender.sendErrorMessage("Only block changes can be rolled back. Use a: with break, place or block.");
            return;
        }
    }
    // A rollback acts on what is still active; a restore acts on what was rolled back.
    query.rolled_back =
        mode == RollbackMode::Rollback ? RolledBackFilter::OnlyActive : RolledBackFilter::OnlyRolledBack;
    // Undo the newest change first when rolling back, redo the oldest first when restoring.
    query.order = mode == RollbackMode::Rollback ? ResultOrder::NewestFirst : ResultOrder::OldestFirst;
    query.limit = log_.config().rollback.max_records + 1; // one extra tells us the search was too broad

    planning_ = true;
    sender.sendMessage(ColorFormat::Gray + "Searching...");
    auto outcome = std::make_shared<PlanOutcome>();
    log_.runJob(
        [query, mode, outcome, max_records = log_.config().rollback.max_records](LogStore &store) {
            auto rows = store.query(query);
            if (!rows.ok()) {
                outcome->error = rows.error;
                return;
            }
            if (rows.value.size() > max_records) {
                outcome->too_many = true;
                return;
            }
            outcome->plan = planRollback(rows.value, mode);
        },
        [this, outcome, mode, reply = ReplyTarget::to(sender), requester = requesterOf(sender), description,
         who = sender.getName()]() {
            onPlanned(outcome, mode, reply, requester, description, who);
        });
}

void RollbackCommand::onPlanned(const std::shared_ptr<PlanOutcome> &outcome, RollbackMode mode,
                                const ReplyTarget &reply, const Requester &requester, const std::string &description,
                                const std::string &who)
{
    planning_ = false;
    auto &server = plugin_.getServer();
    if (!outcome->error.empty()) {
        reply.send(server, {ColorFormat::Red + "The search failed: " + outcome->error});
        return;
    }
    if (outcome->too_many) {
        reply.send(server, {ColorFormat::Red + std::format("That matches more than {} log entries. Narrow it with a "
                                                           "shorter t: or a smaller r:.",
                                                           log_.config().rollback.max_records)});
        return;
    }
    if (outcome->plan.changes.empty()) {
        reply.send(server,
                   {ColorFormat::Gray + "Nothing to " + (mode == RollbackMode::Rollback ? "roll back." : "restore.")});
        return;
    }

    PendingOperation operation;
    operation.mode = mode;
    operation.plan = std::make_shared<RollbackPlan>(std::move(outcome->plan));
    operation.description = description;
    operation.expires =
        std::chrono::steady_clock::now() + std::chrono::seconds(log_.config().rollback.confirm_timeout_seconds);

    const RollbackPlan &plan = *operation.plan;
    const std::string summary = std::format("{} block changes from {} log entries in {} chunks", plan.changes.size(),
                                            plan.record_ids.size(), plan.chunk_count);
    if (plan.record_ids.size() < log_.config().rollback.confirm_threshold) {
        begin(std::move(operation), reply, requester, who);
        return;
    }
    reply.send(server, {ColorFormat::Gold + "This would " +
                            (mode == RollbackMode::Rollback ? "roll back " : "restore ") + summary + ".",
                        ColorFormat::Gold + std::format("Run /bp confirm within {} seconds to go ahead.",
                                                        log_.config().rollback.confirm_timeout_seconds)});
    pending_[requester] = std::move(operation);
}

void RollbackCommand::confirm(const endstone::CommandSender &sender)
{
    const Requester requester = requesterOf(sender);
    const auto found = pending_.find(requester);
    if (found == pending_.end()) {
        sender.sendErrorMessage("There is nothing waiting for confirmation.");
        return;
    }
    PendingOperation operation = std::move(found->second);
    pending_.erase(found);
    if (std::chrono::steady_clock::now() > operation.expires) {
        sender.sendErrorMessage("That confirmation has expired. Run the command again.");
        return;
    }
    if (busy()) {
        sender.sendErrorMessage("Another rollback, restore or undo is still running. Wait for it to finish.");
        return;
    }
    begin(std::move(operation), ReplyTarget::to(sender), requester, sender.getName());
}

void RollbackCommand::begin(PendingOperation operation, const ReplyTarget &reply, const Requester &requester,
                            const std::string &who)
{
    auto &server = plugin_.getServer();
    const std::shared_ptr<RollbackPlan> plan = operation.plan;

    std::vector<BlockTarget> targets;
    targets.reserve(plan->changes.size());
    for (const BlockChange &change : plan->changes) {
        targets.push_back(BlockTarget{change.position, change.type, change.state});
    }
    reply.send(server, {ColorFormat::Gray + std::format("Applying {} block changes in {} chunks...",
                                                        plan->changes.size(), plan->chunk_count)});

    applier_.start(
        std::move(targets), true,
        [this, reply](std::size_t finished, std::size_t all) {
            reply.send(plugin_.getServer(),
                       {ColorFormat::Gray + std::format("Working... {} of {} blocks", finished, all)});
        },
        [this, plan, mode = operation.mode, reply, requester, description = operation.description,
         who](ApplyOutcome outcome) {
            onApplied(std::move(outcome), plan, mode, reply, requester, description, who);
        });
}

void RollbackCommand::onApplied(ApplyOutcome outcome, const std::shared_ptr<RollbackPlan> &plan, RollbackMode mode,
                                const ReplyTarget &reply, const Requester &requester, const std::string &description,
                                const std::string &who)
{
    std::size_t applied = 0;
    std::size_t unchanged = 0;
    std::size_t failed = 0;
    std::size_t unloaded = 0;
    std::vector<std::int64_t> settled; // log entries whose block is now in the wanted state
    for (std::size_t i = 0; i < outcome.status.size(); ++i) {
        switch (outcome.status[i]) {
        case ChangeStatus::Applied:
        case ChangeStatus::Unchanged:
            (outcome.status[i] == ChangeStatus::Applied ? applied : unchanged) += 1;
            settled.insert(settled.end(), plan->record_ids.begin() + plan->changes[i].first_record,
                           plan->record_ids.begin() + plan->changes[i].first_record + plan->changes[i].record_count);
            break;
        case ChangeStatus::Unloaded:
            ++unloaded;
            break;
        default:
            ++failed;
            break;
        }
    }

    std::vector<std::string> lines;
    lines.push_back(ColorFormat::Green + verbPast(mode) + std::format(" {} blocks", applied) +
                    std::format(" in {} s", seconds(outcome.duration)) +
                    (unchanged > 0 ? std::format(" ({} were already correct)", unchanged) : std::string()) + ".");
    if (unloaded > 0) {
        lines.push_back(ColorFormat::Gold + std::format("{} blocks were skipped because their chunks are not loaded. "
                                                        "Stand near them and run the same command again.",
                                                        unloaded));
    }
    if (failed > 0) {
        lines.push_back(ColorFormat::Red + std::format("{} blocks could not be written (a block type this server does "
                                                       "not know, or damaged data).",
                                                       failed));
    }
    if (!outcome.journal.empty()) {
        lines.push_back(ColorFormat::Gray + "Run /bp undo to put the blocks back as they were before.");
    }
    reply.send(plugin_.getServer(), lines);
    plugin_.getLogger().info("{} {} {} blocks ({} log entries) [{}]", who,
                             mode == RollbackMode::Rollback ? "rolled back" : "restored", applied, settled.size(),
                             description);

    if (!outcome.journal.empty() || !settled.empty()) {
        LastOperation last;
        last.mode = mode;
        last.journal = std::move(outcome.journal);
        last.marked_records = settled;
        last_[requester] = std::move(last);
    }
    markRecords(std::move(settled), mode == RollbackMode::Rollback, reply);
}

void RollbackCommand::markRecords(std::vector<std::int64_t> ids, bool rolled_back, const ReplyTarget &reply)
{
    if (ids.empty()) {
        return;
    }
    auto error = std::make_shared<std::string>();
    log_.runJob(
        [ids = std::move(ids), rolled_back, error](LogStore &store) {
            *error = store.setRolledBack(ids, rolled_back).error;
        },
        [this, error, reply]() {
            if (!error->empty()) {
                reply.send(plugin_.getServer(),
                           {ColorFormat::Red + "The blocks were changed, but the log could not be updated: " + *error});
            }
        });
}

void RollbackCommand::undo(const endstone::CommandSender &sender)
{
    const Requester requester = requesterOf(sender);
    const auto found = last_.find(requester);
    if (found == last_.end()) {
        sender.sendErrorMessage("There is nothing to undo.");
        return;
    }
    if (busy()) {
        sender.sendErrorMessage("Another rollback, restore or undo is still running. Wait for it to finish.");
        return;
    }
    LastOperation operation = found->second; // kept until the undo has fully worked
    std::vector<BlockTarget> targets;
    targets.reserve(operation.journal.size());
    for (auto entry = operation.journal.rbegin(); entry != operation.journal.rend(); ++entry) {
        targets.push_back(BlockTarget{entry->position, entry->type, entry->state});
    }
    const ReplyTarget reply = ReplyTarget::to(sender);
    reply.send(plugin_.getServer(), {ColorFormat::Gray + std::format("Undoing {} block changes...", targets.size())});
    applier_.start(
        std::move(targets), false,
        [this, reply](std::size_t finished, std::size_t all) {
            reply.send(plugin_.getServer(),
                       {ColorFormat::Gray + std::format("Working... {} of {} blocks", finished, all)});
        },
        [this, operation = std::move(operation), reply, requester](ApplyOutcome outcome) mutable {
            onUndone(std::move(outcome), std::move(operation), reply, requester);
        });
}

void RollbackCommand::onUndone(ApplyOutcome outcome, LastOperation operation, const ReplyTarget &reply,
                               const Requester &requester)
{
    const std::size_t total = outcome.status.size();
    const std::size_t done =
        static_cast<std::size_t>(std::count_if(outcome.status.begin(), outcome.status.end(), [](ChangeStatus status) {
            return status == ChangeStatus::Applied || status == ChangeStatus::Unchanged;
        }));
    if (done < total) {
        reply.send(plugin_.getServer(),
                   {ColorFormat::Gold + std::format("Undid {} of {} blocks; the rest are in chunks that are not loaded "
                                                    "or could not be written. Run /bp undo again to finish.",
                                                    done, total)});
        return; // the journal stays, so a second /bp undo can finish the job
    }
    reply.send(plugin_.getServer(), {ColorFormat::Green + std::format("Undone: {} blocks put back in {} s.", done,
                                                                      seconds(outcome.duration))});
    // Undoing a rollback makes the entries active again; undoing a restore marks them rolled back again.
    markRecords(std::move(operation.marked_records), operation.mode == RollbackMode::Restore, reply);
    last_.erase(requester);
}

} // namespace basic_protect
