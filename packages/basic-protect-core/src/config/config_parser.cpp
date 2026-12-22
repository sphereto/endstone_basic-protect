#include "config/config_parser.h"

#include "logging/ascii_lowercase.h"
#include "logging/type_name.h"
#include "query/query_parser.h"

// toml++ is built here without exceptions: a bad file comes back as an error value, never as a throw.
#define TOML_EXCEPTIONS        0
#define TOML_HEADER_ONLY       1
#define TOML_ENABLE_FORMATTERS 0
#include <algorithm>
#include <format>
#include <initializer_list>
#include <toml.hpp>

namespace basic_protect {

namespace {

using Warnings = std::vector<std::string>;

std::string label(std::string_view section, std::string_view key)
{
    return std::string(section) + "." + std::string(key);
}

const toml::table *sectionOf(const toml::table &root, std::string_view name, Warnings &warnings)
{
    const toml::node *node = root.get(name);
    if (node == nullptr) {
        return nullptr;
    }
    if (const toml::table *table = node->as_table()) {
        return table;
    }
    warnings.push_back(std::format("[{}] must be a section, not a single value; it was ignored.", name));
    return nullptr;
}

void warnUnknown(const toml::table *table, std::string_view section, std::initializer_list<std::string_view> known,
                 Warnings &warnings)
{
    if (table == nullptr) {
        return;
    }
    for (const auto &entry : *table) {
        const std::string_view key = entry.first.str();
        if (std::find(known.begin(), known.end(), key) == known.end()) {
            warnings.push_back(std::format("Unknown option '{}' was ignored (a typo?).", label(section, key)));
        }
    }
}

void readBool(const toml::table *table, std::string_view section, std::string_view key, bool &target,
              Warnings &warnings)
{
    const toml::node *node = table != nullptr ? table->get(key) : nullptr;
    if (node == nullptr) {
        return;
    }
    if (const auto *value = node->as_boolean()) {
        target = value->get();
        return;
    }
    warnings.push_back(std::format("{} must be true or false; using {}.", label(section, key), target));
}

template <typename Int>
void readInt(const toml::table *table, std::string_view section, std::string_view key, Int &target, std::int64_t lowest,
             std::int64_t highest, Warnings &warnings)
{
    const toml::node *node = table != nullptr ? table->get(key) : nullptr;
    if (node == nullptr) {
        return;
    }
    const auto *value = node->as_integer();
    if (value == nullptr || value->get() < lowest || value->get() > highest) {
        warnings.push_back(std::format("{} must be a whole number from {} to {}; using {}.", label(section, key),
                                       lowest, highest, target));
        return;
    }
    target = static_cast<Int>(value->get());
}

// Returns false when the key is absent or not a list of text; `values` is only filled for a valid list.
bool readStrings(const toml::table *table, std::string_view section, std::string_view key,
                 std::vector<std::string> &values, Warnings &warnings)
{
    const toml::node *node = table != nullptr ? table->get(key) : nullptr;
    if (node == nullptr) {
        return false;
    }
    const toml::array *array = node->as_array();
    if (array == nullptr) {
        warnings.push_back(
            std::format("{} must be a list of text, like [\"a\", \"b\"]; it was ignored.", label(section, key)));
        return false;
    }
    values.clear();
    for (const toml::node &element : *array) {
        if (const auto *text = element.as_string()) {
            values.push_back(text->get());
        }
        else {
            warnings.push_back(std::format("{} has an entry that is not text; it was ignored.", label(section, key)));
        }
    }
    return true;
}

void addUnique(std::vector<std::string> &list, std::string value)
{
    if (!value.empty() && std::find(list.begin(), list.end(), value) == list.end()) {
        list.push_back(std::move(value));
    }
}

void readNameList(const toml::table *table, std::string_view section, std::string_view key,
                  std::vector<std::string> &target, bool as_type, Warnings &warnings)
{
    std::vector<std::string> raw;
    if (!readStrings(table, section, key, raw, warnings)) {
        return;
    }
    target.clear();
    for (const std::string &name : raw) {
        addUnique(target, as_type ? normalizeTypeName(name) : asciiLowercase(name));
    }
}

void readDatabaseFile(const toml::table *table, std::string &target, Warnings &warnings)
{
    const toml::node *node = table != nullptr ? table->get("database_file") : nullptr;
    if (node == nullptr) {
        return;
    }
    const auto *text = node->as_string();
    // A plain file name only: the file always lives in the plugin's data folder.
    if (text == nullptr || text->get().empty() || text->get().find_first_of("/\\") != std::string::npos ||
        text->get().find("..") != std::string::npos) {
        warnings.push_back(std::format("storage.database_file must be a plain file name like \"log.db\" (no folders); "
                                       "using \"{}\".",
                                       target));
        return;
    }
    target = text->get();
}

void readDimensions(const toml::table *table, std::vector<Dimension> &target, Warnings &warnings)
{
    std::vector<std::string> names;
    if (!readStrings(table, "filters", "dimensions", names, warnings)) {
        return;
    }
    std::vector<Dimension> parsed;
    for (const std::string &name : names) {
        const auto dimension = parseDimension(name);
        if (!dimension) {
            warnings.push_back(std::format("filters.dimensions has an unknown dimension '{}' (use \"overworld\", "
                                           "\"nether\" or \"end\"); it was ignored.",
                                           name));
        }
        else if (std::find(parsed.begin(), parsed.end(), *dimension) == parsed.end()) {
            parsed.push_back(*dimension);
        }
    }
    if (parsed.empty() && !names.empty()) {
        warnings.push_back("filters.dimensions has no valid dimension; logging all of them.");
        return;
    }
    target = std::move(parsed); // an empty list means nothing is logged anywhere, which is what was written
}

} // namespace

ConfigResult parseConfig(std::string_view text)
{
    ConfigResult result;
    toml::parse_result parsed = toml::parse(text);
    if (!parsed) {
        const toml::parse_error &error = parsed.error();
        result.error = std::format("config.toml is not valid TOML: {} (line {}, column {}).", error.description(),
                                   error.source().begin.line, error.source().begin.column);
        return result;
    }
    const toml::table &root = parsed.table();
    PluginConfig &config = result.config;
    Warnings &warnings = result.warnings;

    for (const auto &entry : root) {
        const std::string_view key = entry.first.str();
        if (key != "config_version" && key != "logging" && key != "filters" && key != "storage" && key != "lookup" &&
            key != "rollback" && key != "experimental") {
            warnings.push_back(std::format("Unknown section or option '{}' was ignored (a typo?).", key));
        }
    }
    if (const toml::node *version = root.get("config_version")) {
        const auto *number = version->as_integer();
        if (number != nullptr && number->get() > kConfigVersion) {
            warnings.push_back(
                "config.toml was written for a newer version of the plugin; some options may be ignored.");
        }
    }

    const toml::table *logging = sectionOf(root, "logging", warnings);
    warnUnknown(logging, "logging",
                {"block_changes", "explosions", "mob_kills", "mob_deaths", "mob_spawns", "item_drops", "item_pickups",
                 "sessions"},
                warnings);
    readBool(logging, "logging", "block_changes", config.sources.block_changes, warnings);
    readBool(logging, "logging", "explosions", config.sources.explosions, warnings);
    readBool(logging, "logging", "mob_kills", config.sources.mob_kills, warnings);
    readBool(logging, "logging", "mob_deaths", config.sources.mob_deaths, warnings);
    readBool(logging, "logging", "mob_spawns", config.sources.mob_spawns, warnings);
    readBool(logging, "logging", "item_drops", config.sources.item_drops, warnings);
    readBool(logging, "logging", "item_pickups", config.sources.item_pickups, warnings);
    readBool(logging, "logging", "sessions", config.sources.sessions, warnings);

    const toml::table *filters = sectionOf(root, "filters", warnings);
    warnUnknown(filters, "filters", {"dimensions", "ignore_players", "ignore_blocks", "ignore_mobs"}, warnings);
    readDimensions(filters, config.filters.dimensions, warnings);
    readNameList(filters, "filters", "ignore_players", config.filters.ignore_players, false, warnings);
    readNameList(filters, "filters", "ignore_blocks", config.filters.ignore_blocks, true, warnings);
    readNameList(filters, "filters", "ignore_mobs", config.filters.ignore_mobs, true, warnings);

    const toml::table *storage = sectionOf(root, "storage", warnings);
    warnUnknown(
        storage, "storage",
        {"database_file", "flush_interval_seconds", "flush_threshold", "max_buffered_records", "retention_days"},
        warnings);
    readDatabaseFile(storage, config.storage.database_file, warnings);
    readInt(storage, "storage", "flush_interval_seconds", config.storage.flush_interval_seconds, 1, 3600, warnings);
    readInt(storage, "storage", "flush_threshold", config.storage.flush_threshold, 100, 1'000'000, warnings);
    readInt(storage, "storage", "max_buffered_records", config.storage.max_buffered_records, 1'000, 5'000'000,
            warnings);
    readInt(storage, "storage", "retention_days", config.storage.retention_days, 0, 36'500, warnings);
    if (config.storage.max_buffered_records < config.storage.flush_threshold) {
        warnings.push_back("storage.max_buffered_records is below storage.flush_threshold; raised to match it.");
        config.storage.max_buffered_records = config.storage.flush_threshold;
    }

    const toml::table *lookup = sectionOf(root, "lookup", warnings);
    warnUnknown(lookup, "lookup", {"max_radius", "rows_shown"}, warnings);
    readInt(lookup, "lookup", "max_radius", config.lookup.max_radius, 1, 2'000, warnings);
    readInt(lookup, "lookup", "rows_shown", config.lookup.rows_shown, 1, 50, warnings);

    const toml::table *rollback = sectionOf(root, "rollback", warnings);
    warnUnknown(rollback, "rollback",
                {"max_records", "confirm_threshold", "confirm_timeout_seconds", "max_changes_per_tick",
                 "tick_budget_ms", "unloaded_chunk_wait_seconds", "progress_interval_seconds"},
                warnings);
    readInt(rollback, "rollback", "max_records", config.rollback.max_records, 1'000, 5'000'000, warnings);
    readInt(rollback, "rollback", "confirm_threshold", config.rollback.confirm_threshold, 0, 5'000'000, warnings);
    readInt(rollback, "rollback", "confirm_timeout_seconds", config.rollback.confirm_timeout_seconds, 5, 600, warnings);
    readInt(rollback, "rollback", "max_changes_per_tick", config.rollback.max_changes_per_tick, 10, 100'000, warnings);
    readInt(rollback, "rollback", "tick_budget_ms", config.rollback.tick_budget_ms, 1, 40, warnings);
    readInt(rollback, "rollback", "unloaded_chunk_wait_seconds", config.rollback.unloaded_chunk_wait_seconds, 0, 600,
            warnings);
    readInt(rollback, "rollback", "progress_interval_seconds", config.rollback.progress_interval_seconds, 1, 60,
            warnings);

    const toml::table *experimental = sectionOf(root, "experimental", warnings);
    warnUnknown(experimental, "experimental", {"suspect_player_for_explosions", "suspect_radius"}, warnings);
    readBool(experimental, "experimental", "suspect_player_for_explosions",
             config.experimental.suspect_player_for_explosions, warnings);
    readInt(experimental, "experimental", "suspect_radius", config.experimental.suspect_radius, 1, 128, warnings);

    return result;
}

std::vector<std::string> optionsNeedingRestart(const PluginConfig &running, const PluginConfig &wanted)
{
    std::vector<std::string> changed;
    const auto check = [&changed](bool differs, const char *name) {
        if (differs) {
            changed.emplace_back(name);
        }
    };
    check(running.sources.block_changes != wanted.sources.block_changes, "logging.block_changes");
    check(running.sources.explosions != wanted.sources.explosions, "logging.explosions");
    check(running.sources.mob_kills != wanted.sources.mob_kills, "logging.mob_kills");
    check(running.sources.mob_deaths != wanted.sources.mob_deaths, "logging.mob_deaths");
    check(running.sources.mob_spawns != wanted.sources.mob_spawns, "logging.mob_spawns");
    check(running.sources.item_drops != wanted.sources.item_drops, "logging.item_drops");
    check(running.sources.item_pickups != wanted.sources.item_pickups, "logging.item_pickups");
    check(running.sources.sessions != wanted.sources.sessions, "logging.sessions");
    check(running.storage.database_file != wanted.storage.database_file, "storage.database_file");
    check(running.storage.flush_interval_seconds != wanted.storage.flush_interval_seconds,
          "storage.flush_interval_seconds");
    check(running.storage.max_buffered_records != wanted.storage.max_buffered_records, "storage.max_buffered_records");
    return changed;
}

PluginConfig withRestartOptionsKept(const PluginConfig &running, PluginConfig wanted)
{
    wanted.sources = running.sources;
    wanted.storage.database_file = running.storage.database_file;
    wanted.storage.flush_interval_seconds = running.storage.flush_interval_seconds;
    wanted.storage.max_buffered_records = running.storage.max_buffered_records;
    return wanted;
}

std::string defaultConfigText()
{
    return R"toml(# BasicProtect configuration.
#
# Edit this file, then run /bp reload in game or in the console. Options marked [restart] only take effect after the
# server is restarted; /bp reload tells you when you changed one of those.
# A wrong value never stops the plugin: it is reported and the default is used instead.

config_version = 1

# What gets logged. Turning a source off means its events are not even listened to, so it costs nothing. [restart]
[logging]
block_changes = true   # players breaking and placing blocks
explosions    = true   # blocks destroyed by explosions (the cause shows as #tnt, #creeper, ...)
mob_kills     = true   # a player killing a mob
mob_deaths    = false  # mobs dying from anything else (fall, fire, other mobs)
mob_spawns    = false  # mobs appearing; very frequent
item_drops    = false  # players dropping items
item_pickups  = false  # players picking items up; very frequent
sessions      = true   # players joining and leaving

# What to leave out of the log. These apply right after /bp reload.
[filters]
# Only these dimensions are logged: "overworld", "nether", "end". An empty list logs nothing.
dimensions     = ["overworld", "nether", "end"]
# Players whose actions are never logged (case does not matter), for example ["AdminAlex"].
ignore_players = []
# Block types that are never logged when broken, placed or exploded, for example ["minecraft:grass_block"].
# "stone" is read as "minecraft:stone".
ignore_blocks  = []
# Mob types that are never logged, for example ["minecraft:bat", "minecraft:chicken"].
ignore_mobs    = []

[storage]
# The log database, inside the plugin's data folder. A plain file name. [restart]
database_file          = "log.db"
# Buffered records are written to disk this often (1 to 3600 seconds). [restart]
flush_interval_seconds = 5
# ...or sooner, when this many records are waiting.
flush_threshold        = 20000
# If the database cannot keep up and this many records are waiting, new ones are dropped (and counted). [restart]
max_buffered_records   = 200000
# Records older than this many days are deleted automatically (checked at startup and then daily). 0 keeps everything.
retention_days         = 0

[lookup]
# The largest radius (r:) allowed in /bp lookup, /bp rollback and /bp restore.
max_radius = 100
# How many results /bp lookup shows (the newest ones).
rows_shown = 15

[rollback]
# A rollback or restore matching more log entries than this is refused: narrow the search.
max_records                 = 500000
# From this many entries on, the operation needs /bp confirm first. 0 asks every time.
confirm_threshold           = 2000
confirm_timeout_seconds     = 30
# Blocks are written a few per tick so the server keeps running: at most this many per tick...
max_changes_per_tick        = 1000
# ...and at most this many milliseconds per tick (a tick is 50 ms).
tick_budget_ms              = 2
# Blocks in chunks that are not loaded wait this long to load, then are skipped.
unloaded_chunk_wait_seconds = 30
progress_interval_seconds   = 3

# Features that rest on guesses or on thin API support. All off by default.
[experimental]
# For explosions, note the nearest player at that moment as a likely cause, shown as
# "(nearest player, a guess: Steve, 6 blocks)". It is only a hint: a TNT cannon, redstone or a creeper that was
# provoked from far away will point at the wrong person or at nobody. Rollbacks never use it.
suspect_player_for_explosions = false
# Only players within this many blocks count (1 to 128).
suspect_radius                = 32
)toml";
}

} // namespace basic_protect
