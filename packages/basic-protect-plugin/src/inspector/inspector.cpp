#include "inspector/inspector.h"

#include "logging/world_mapping.h"
#include "lookup/lookup_report.h"

#include <endstone/block/block.h>
#include <format>

namespace basic_protect {

namespace {

constexpr std::size_t kRowsShown = 10;
constexpr auto kClickCooldown = std::chrono::milliseconds(250);

} // namespace

Inspector::Inspector(LogService &log, endstone::Server &server) : log_(log), server_(server) {}

bool Inspector::toggle(const endstone::Player &player)
{
    const endstone::UUID id = player.getUniqueId();
    if (inspecting_.erase(id) > 0) {
        last_inspect_.erase(id);
        return false;
    }
    inspecting_.insert(id);
    return true;
}

bool Inspector::isInspecting(const endstone::Player &player) const
{
    return inspecting_.contains(player.getUniqueId());
}

void Inspector::onQuit(endstone::PlayerQuitEvent &event)
{
    const endstone::UUID id = event.getPlayer().getUniqueId();
    inspecting_.erase(id);
    last_inspect_.erase(id);
}

void Inspector::onBlockBreak(endstone::BlockBreakEvent &event)
{
    if (isInspecting(event.getPlayer())) {
        event.setCancelled(true);
    }
}

void Inspector::onBlockPlace(endstone::BlockPlaceEvent &event)
{
    if (isInspecting(event.getPlayer())) {
        event.setCancelled(true);
    }
}

void Inspector::onInteract(endstone::PlayerInteractEvent &event)
{
    using Action = endstone::PlayerInteractEvent::Action;
    endstone::Player &player = event.getPlayer();
    if (!isInspecting(player)) {
        return;
    }
    const Action action = event.getAction();
    if ((action != Action::LeftClickBlock && action != Action::RightClickBlock) || event.getBlock() == nullptr) {
        return;
    }
    event.setCancelled(true);
    try {
        if (action == Action::LeftClickBlock) {
            inspect(player, *event.getBlock());
        }
        else {
            const std::unique_ptr<endstone::Block> neighbour = event.getBlock()->getRelative(event.getBlockFace());
            inspect(player, *neighbour);
        }
    }
    catch (...) {
        log_.noteEventError();
    }
}

void Inspector::inspect(const endstone::Player &player, const endstone::Block &block)
{
    const auto now = std::chrono::steady_clock::now();
    auto &last = last_inspect_[player.getUniqueId()];
    if (now - last < kClickCooldown) {
        return;
    }
    last = now;

    const auto dimension = toLogDimension(block.getDimension().getType());
    if (!dimension) {
        player.sendErrorMessage("This dimension is not logged.");
        return;
    }
    QueryRequest request;
    request.query.box = BlockBox::around(BlockPosition{*dimension, block.getX(), block.getY(), block.getZ()}, 0);
    request.query.limit = kRowsShown;
    request.query.order = ResultOrder::NewestFirst;

    ReportOptions options;
    options.title = std::format("{}, {}, {} ({})", block.getX(), block.getY(), block.getZ(), dimensionName(*dimension));
    options.show_position = false;

    const std::int64_t asked_at = unixNow();
    log_.runQuery(std::move(request),
                  [this, target = ReplyTarget::to(player), options, asked_at](QueryOutcome outcome) {
                      target.send(server_, buildReport(options, outcome, log_.names(), asked_at));
                  });
}

} // namespace basic_protect
