#include "plugin.h"

#include "logging/ascii_lowercase.h"
#include "lookup/lookup_report.h"
#include "version.h"

#include <endstone/color_format.h>
#include <endstone/event/event_priority.h>
#include <endstone/logger.h>
#include <endstone/plugin/plugin_manager.h>
#include <endstone/server.h>
#include <format>

// Plugin metadata: name, version, main class, commands and permissions.
// Every command needs a command(...) entry and a permission(...) entry here.
ENDSTONE_PLUGIN(/*name=*/"basic_protect", /*version=*/BASIC_PROTECT_VERSION,
                /*main_class=*/basic_protect::BasicProtectPlugin)
{
    prefix = "BasicProtect";
    description =
        "CoreProtect-style block, mob and player action logging with fast rollback for Endstone Bedrock servers";
    website = "https://github.com/Sphereto/endstone_basic-protect";
    authors = {"Sphereto"};

    // One command with subcommands. A sender may run it with any one of the subcommand permissions; each subcommand
    // checks its own permission again in onCommand.
    command("bp")
        .description("Look up and inspect logged player actions")
        .usages("/bp help", "/bp status", "/bp inspect", "/bp lookup <filters: message>",
                "/bp rollback <filters: message>", "/bp restore <filters: message>", "/bp confirm", "/bp undo",
                "/bp reload")
        .aliases("basicprotect")
        .permissions("basic_protect.command.lookup", "basic_protect.command.inspect", "basic_protect.command.status",
                     "basic_protect.command.rollback", "basic_protect.command.reload");

    permission("basic_protect.command.lookup")
        .description("Allow searching the log with /bp lookup.")
        .default_(endstone::PermissionDefault::Operator);
    permission("basic_protect.command.inspect")
        .description("Allow inspecting blocks with /bp inspect.")
        .default_(endstone::PermissionDefault::Operator);
    permission("basic_protect.command.rollback")
        .description("Allow /bp rollback, /bp restore, /bp confirm and /bp undo, which change blocks in the world.")
        .default_(endstone::PermissionDefault::Operator);
    permission("basic_protect.command.reload")
        .description("Allow /bp reload, which rereads config.toml.")
        .default_(endstone::PermissionDefault::Operator);
    permission("basic_protect.command.status")
        .description("Allow viewing the log status with /bp status.")
        .default_(endstone::PermissionDefault::Operator);
    permission("basic_protect.command")
        .description("Allow every BasicProtect command.")
        .default_(endstone::PermissionDefault::Operator)
        .children("basic_protect.command.lookup", true)
        .children("basic_protect.command.inspect", true)
        .children("basic_protect.command.status", true)
        .children("basic_protect.command.rollback", true)
        .children("basic_protect.command.reload", true);
}

namespace basic_protect {

void BasicProtectPlugin::onEnable()
{
    config_ = std::make_unique<ConfigHolder>(getDataFolder() / "config.toml");
    const ConfigReport loaded = config_->load();
    if (!loaded.ok()) {
        getLogger().error("BasicProtect cannot start: {}", loaded.error);
        getServer().getPluginManager().disablePlugin(*this);
        return;
    }
    for (const std::string &warning : loaded.warnings) {
        getLogger().warning("config.toml: {}", warning);
    }
    const LogSources sources = config_->config().sources;
    log_ = std::make_unique<LogService>(*this, *config_);
    if (const std::string error = log_->start(); !error.empty()) {
        getLogger().error("BasicProtect cannot start: {}", error);
        log_.reset();
        getServer().getPluginManager().disablePlugin(*this);
        return;
    }

    inspector_ = std::make_unique<Inspector>(*log_, getServer());
    lookup_ = std::make_unique<LookupCommand>(*log_, getServer());
    rollback_ = std::make_unique<RollbackCommand>(*this, *log_);

    // The inspector runs first (High) and cancels clicks, so the loggers (Monitor, ignoring cancelled events) never
    // record a block that was only inspected, or one that another plugin refused to let break.
    registerEvent(&Inspector::onInteract, *inspector_, endstone::EventPriority::High);
    registerEvent(&Inspector::onBlockBreak, *inspector_, endstone::EventPriority::High);
    registerEvent(&Inspector::onBlockPlace, *inspector_, endstone::EventPriority::High);
    registerEvent(&Inspector::onQuit, *inspector_);

    // A log source whose switch is off gets no handler at all, so it costs nothing.
    constexpr auto kMonitor = endstone::EventPriority::Monitor;
    if (sources.block_changes) {
        block_listener_ = std::make_unique<BlockLogListener>(*log_);
        registerEvent(&BlockLogListener::onBlockBreak, *block_listener_, kMonitor, true);
        registerEvent(&BlockLogListener::onBlockPlace, *block_listener_, kMonitor, true);
    }
    if (sources.explosions) {
        explosion_listener_ = std::make_unique<ExplosionLogListener>(*log_, getServer());
        registerEvent(&ExplosionLogListener::onActorExplode, *explosion_listener_, kMonitor, true);
        registerEvent(&ExplosionLogListener::onBlockExplode, *explosion_listener_, kMonitor, true);
    }
    if (sources.mob_kills || sources.mob_deaths || sources.mob_spawns) {
        mob_listener_ = std::make_unique<MobLogListener>(*log_);
        if (sources.mob_kills || sources.mob_deaths) {
            registerEvent(&MobLogListener::onActorDeath, *mob_listener_, kMonitor);
        }
        if (sources.mob_spawns) {
            registerEvent(&MobLogListener::onActorSpawn, *mob_listener_, kMonitor, true);
        }
    }
    if (sources.item_drops || sources.item_pickups) {
        item_listener_ = std::make_unique<ItemLogListener>(*log_);
        if (sources.item_drops) {
            registerEvent(&ItemLogListener::onDrop, *item_listener_, kMonitor, true);
        }
        if (sources.item_pickups) {
            registerEvent(&ItemLogListener::onPickup, *item_listener_, kMonitor, true);
        }
    }
    if (sources.sessions) {
        session_listener_ = std::make_unique<SessionLogListener>(*log_);
        registerEvent(&SessionLogListener::onJoin, *session_listener_, kMonitor);
        registerEvent(&SessionLogListener::onQuit, *session_listener_, kMonitor);
    }

    getLogger().info("{} enabled", getName());
}

void BasicProtectPlugin::onDisable()
{
    rollback_.reset();
    lookup_.reset();
    inspector_.reset();
    session_listener_.reset();
    item_listener_.reset();
    mob_listener_.reset();
    explosion_listener_.reset();
    block_listener_.reset();
    if (log_) {
        log_->stop();
        log_.reset();
    }
    config_.reset();
    getLogger().info("{} disabled", getName());
}

bool BasicProtectPlugin::allowed(const endstone::CommandSender &sender, const std::string &permission)
{
    if (sender.hasPermission(permission)) {
        return true;
    }
    sender.sendErrorMessage("You do not have permission to use this command.");
    return false;
}

bool BasicProtectPlugin::onCommand(endstone::CommandSender &sender, const endstone::Command &command,
                                   const std::vector<std::string> &args)
{
    if (command.getName() != "bp") {
        return false;
    }
    const std::string subcommand = args.empty() ? "help" : asciiLowercase(args[0]);

    if (subcommand == "help") {
        sendHelp(sender);
        return true;
    }
    if (!log_) {
        sender.sendErrorMessage("BasicProtect is not running. Check the server log for the reason.");
        return true;
    }
    if (subcommand == "lookup") {
        if (allowed(sender, "basic_protect.command.lookup")) {
            lookup_->run(sender, std::vector<std::string>(args.begin() + 1, args.end()));
        }
        return true;
    }
    if (subcommand == "inspect") {
        if (!allowed(sender, "basic_protect.command.inspect")) {
            return true;
        }
        const endstone::Player *player = sender.asPlayer();
        if (player == nullptr) {
            sender.sendErrorMessage("Inspect mode needs a player: run this command in game.");
            return true;
        }
        const bool now_on = inspector_->toggle(*player);
        sender.sendMessage(now_on ? endstone::ColorFormat::Green + "Inspect mode is on. Left-click a block to see its "
                                                                   "history; right-click to inspect the spot next to "
                                                                   "it. Run /bp inspect again to turn it off."
                                  : endstone::ColorFormat::Gray + "Inspect mode is off.");
        return true;
    }
    if (subcommand == "rollback" || subcommand == "restore") {
        if (allowed(sender, "basic_protect.command.rollback")) {
            rollback_->run(sender, subcommand == "rollback" ? RollbackMode::Rollback : RollbackMode::Restore,
                           std::vector<std::string>(args.begin() + 1, args.end()));
        }
        return true;
    }
    if (subcommand == "confirm" || subcommand == "undo") {
        if (allowed(sender, "basic_protect.command.rollback")) {
            if (subcommand == "confirm") {
                rollback_->confirm(sender);
            }
            else {
                rollback_->undo(sender);
            }
        }
        return true;
    }
    if (subcommand == "reload") {
        if (allowed(sender, "basic_protect.command.reload")) {
            reload(sender);
        }
        return true;
    }
    if (subcommand == "status") {
        if (allowed(sender, "basic_protect.command.status")) {
            sendStatus(sender);
        }
        return true;
    }
    sender.sendErrorMessage("Unknown subcommand '" + args[0] + "'. Try /bp help.");
    return true;
}

void BasicProtectPlugin::sendHelp(const endstone::CommandSender &sender) const
{
    using endstone::ColorFormat;
    sender.sendMessage(ColorFormat::DarkAqua + "BasicProtect " + ColorFormat::Gray + "v" +
                       getDescription().getVersion());
    sender.sendMessage(ColorFormat::White + "/bp inspect" + ColorFormat::Gray + " - click blocks to see their history");
    sender.sendMessage(ColorFormat::White + "/bp lookup <filters>" + ColorFormat::Gray + " - search the log");
    sender.sendMessage(ColorFormat::Gray +
                       "  filters: u:<player,...> t:<3d2h> r:<radius> a:<break,place,...> i:<block,...> "
                       "e:<block,...> d:<dimension>");
    sender.sendMessage(ColorFormat::Gray + "  example: /bp lookup u:Steve t:1h r:20 a:break");
    sender.sendMessage(ColorFormat::White + "/bp rollback <filters>" + ColorFormat::Gray +
                       " - put blocks back as they were (needs t: and u: or r:)");
    sender.sendMessage(ColorFormat::White + "/bp restore <filters>" + ColorFormat::Gray + " - redo a rollback");
    sender.sendMessage(ColorFormat::White + "/bp confirm" + ColorFormat::Gray + " - go ahead with a big rollback");
    sender.sendMessage(ColorFormat::White + "/bp undo" + ColorFormat::Gray +
                       " - take back your last rollback or restore");
    sender.sendMessage(ColorFormat::White + "/bp reload" + ColorFormat::Gray + " - reread config.toml");
    sender.sendMessage(ColorFormat::White + "/bp status" + ColorFormat::Gray + " - show the state of the log");
}

void BasicProtectPlugin::reload(const endstone::CommandSender &sender)
{
    using endstone::ColorFormat;
    const ConfigReport report = config_->reload();
    if (!report.ok()) {
        sender.sendMessage(ColorFormat::Red + "Nothing changed: " + report.error);
        return;
    }
    for (const std::string &warning : report.warnings) {
        sender.sendMessage(ColorFormat::Gold + warning);
    }
    for (const std::string &option : report.restart_needed) {
        sender.sendMessage(ColorFormat::Gold + option + " takes effect after a server restart.");
    }
    log_->purgeExpired(); // retention_days may have changed
    sender.sendMessage(ColorFormat::Green + "Configuration reloaded.");
}

void BasicProtectPlugin::sendStatus(const endstone::CommandSender &sender) const
{
    const LogService::Status status = log_->status();
    sender.sendMessage(endstone::ColorFormat::DarkAqua + "BasicProtect status");
    sender.sendMessage(endstone::ColorFormat::Gray +
                       std::format("Waiting to be written: {}  Written since start: {}  Dropped: {}", status.buffered,
                                   status.written, status.dropped));
    sender.sendMessage(endstone::ColorFormat::Gray + std::format("Names known: {}  Database operations pending: {}",
                                                                 status.names, status.pending_operations));
    sender.sendMessage(endstone::ColorFormat::Gray +
                       std::format("Write failures: {}  Event errors: {}", status.flush_failures, status.event_errors));

    QueryRequest request;
    request.want_rows = false;
    log_->runQuery(std::move(request), [this, target = ReplyTarget::to(sender)](QueryOutcome outcome) {
        target.send(getServer(),
                    {outcome.error.empty()
                         ? endstone::ColorFormat::Gray + std::format("Records in the database: {}", outcome.total)
                         : endstone::ColorFormat::Red + "Could not count the records: " + outcome.error});
    });
}

} // namespace basic_protect
