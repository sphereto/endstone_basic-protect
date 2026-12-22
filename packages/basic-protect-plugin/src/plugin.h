/// @file plugin.h
/// The plugin entry point: lifecycle and command routing. Behavior lives in the feature folders.

#pragma once

#include "config/config_holder.h"
#include "inspector/inspector.h"
#include "logging/block_log_listener.h"
#include "logging/explosion_log_listener.h"
#include "logging/item_log_listener.h"
#include "logging/log_service.h"
#include "logging/mob_log_listener.h"
#include "logging/session_log_listener.h"
#include "lookup/lookup_command.h"
#include "rollback/rollback_command.h"

#include <endstone/command/command.h>
#include <endstone/command/command_sender.h>
#include <endstone/plugin/plugin.h>
#include <memory>
#include <string>
#include <vector>

namespace basic_protect {

// Not final: ENDSTONE_PLUGIN derives its own class from this one.
class BasicProtectPlugin : public endstone::Plugin {
public:
    void onEnable() override;
    void onDisable() override;
    bool onCommand(endstone::CommandSender &sender, const endstone::Command &command,
                   const std::vector<std::string> &args) override;

private:
    void sendHelp(const endstone::CommandSender &sender) const;
    void sendStatus(const endstone::CommandSender &sender) const;
    void reload(const endstone::CommandSender &sender);
    [[nodiscard]] static bool allowed(const endstone::CommandSender &sender, const std::string &permission);

    // Declared in this order so they are destroyed in the reverse: the listeners go before the service they use.
    std::unique_ptr<ConfigHolder> config_;
    std::unique_ptr<LogService> log_;
    std::unique_ptr<BlockLogListener> block_listener_;
    std::unique_ptr<ExplosionLogListener> explosion_listener_;
    std::unique_ptr<MobLogListener> mob_listener_;
    std::unique_ptr<ItemLogListener> item_listener_;
    std::unique_ptr<SessionLogListener> session_listener_;
    std::unique_ptr<Inspector> inspector_;
    std::unique_ptr<LookupCommand> lookup_;
    std::unique_ptr<RollbackCommand> rollback_;
};

} // namespace basic_protect
