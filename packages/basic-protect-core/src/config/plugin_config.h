/// @file plugin_config.h
/// Every setting of the plugin, with its default. Read from config.toml by parseConfig. No Endstone dependency.

#pragma once

#include "logging/chunk_key.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace basic_protect {

/// What gets logged. A source that is off has no event handler at all.
struct LogSources {
    bool block_changes = true; ///< players breaking and placing blocks
    bool explosions = true;    ///< blocks destroyed by explosions
    bool mob_kills = true;     ///< a player killing a mob
    bool mob_deaths = false;   ///< mobs dying from anything else
    bool mob_spawns = false;   ///< mobs appearing; very frequent
    bool item_drops = false;   ///< players dropping items
    bool item_pickups = false; ///< players picking items up; very frequent
    bool sessions = true;      ///< players joining and leaving

    bool operator==(const LogSources &) const = default;
};

/// What to leave out. Names are stored already normalized (lowercase players, "minecraft:..." types).
struct FilterConfig {
    std::vector<Dimension> dimensions{Dimension::Overworld, Dimension::Nether, Dimension::End};
    std::vector<std::string> ignore_players;
    std::vector<std::string> ignore_blocks;
    std::vector<std::string> ignore_mobs;

    bool operator==(const FilterConfig &) const = default;
};

struct StorageConfig {
    std::string database_file = "log.db";
    int flush_interval_seconds = 5;
    std::size_t flush_threshold = 20'000;
    std::size_t max_buffered_records = 200'000;
    int retention_days = 0; ///< records older than this are deleted automatically; 0 keeps everything

    bool operator==(const StorageConfig &) const = default;
};

struct LookupConfig {
    int max_radius = 100;
    std::size_t rows_shown = 15;

    bool operator==(const LookupConfig &) const = default;
};

struct RollbackConfig {
    std::size_t max_records = 500'000;
    std::size_t confirm_threshold = 2'000;
    int confirm_timeout_seconds = 30;
    std::size_t max_changes_per_tick = 1'000;
    int tick_budget_ms = 2;
    int unloaded_chunk_wait_seconds = 30;
    int progress_interval_seconds = 3;

    bool operator==(const RollbackConfig &) const = default;
};

/// Features that rest on guesses or on thin API support. All off by default.
struct ExperimentalConfig {
    /// Guess who caused an explosion: the nearest player at that moment (see docs).
    bool suspect_player_for_explosions = false;
    int suspect_radius = 32;

    bool operator==(const ExperimentalConfig &) const = default;
};

struct PluginConfig {
    LogSources sources;
    FilterConfig filters;
    StorageConfig storage;
    LookupConfig lookup;
    RollbackConfig rollback;
    ExperimentalConfig experimental;

    bool operator==(const PluginConfig &) const = default;
};

} // namespace basic_protect
