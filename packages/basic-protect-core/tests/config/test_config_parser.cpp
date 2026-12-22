#include "config/config_parser.h"
#include "test_framework.h"

using basic_protect::Dimension;
using basic_protect::parseConfig;
using basic_protect::PluginConfig;

namespace {

bool mentions(const std::vector<std::string> &warnings, const std::string &text)
{
    for (const std::string &warning : warnings) {
        if (warning.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

} // namespace

TEST(theDefaultFileParsesToTheDefaultsWithoutWarnings)
{
    const auto result = parseConfig(basic_protect::defaultConfigText());
    CHECK(result.ok());
    CHECK(result.warnings.empty());
    CHECK(result.config == PluginConfig{});
}

TEST(anEmptyFileGivesTheDefaults)
{
    const auto result = parseConfig("");
    CHECK(result.ok());
    CHECK(result.config == PluginConfig{});
}

TEST(valuesAreRead)
{
    const auto result = parseConfig(R"(
[logging]
mob_spawns = true
explosions = false
[filters]
dimensions = ["nether"]
ignore_players = ["AdminAlex", "adminalex"]
ignore_blocks = ["Grass_Block", "custom:thing"]
ignore_mobs = ["bat"]
[storage]
database_file = "other.db"
retention_days = 30
[lookup]
rows_shown = 20
[rollback]
confirm_threshold = 0
tick_budget_ms = 5
[experimental]
suspect_player_for_explosions = true
suspect_radius = 16
)");
    CHECK(result.ok());
    CHECK(result.warnings.empty());
    CHECK(result.config.sources.mob_spawns);
    CHECK(!result.config.sources.explosions);
    CHECK_EQ(result.config.filters.dimensions.size(), std::size_t{1});
    CHECK(result.config.filters.dimensions[0] == Dimension::Nether);
    CHECK_EQ(result.config.filters.ignore_players.size(), std::size_t{1}); // same name twice
    CHECK_EQ(result.config.filters.ignore_players[0], std::string("adminalex"));
    CHECK_EQ(result.config.filters.ignore_blocks[0], std::string("minecraft:grass_block"));
    CHECK_EQ(result.config.filters.ignore_blocks[1], std::string("custom:thing"));
    CHECK_EQ(result.config.filters.ignore_mobs[0], std::string("minecraft:bat"));
    CHECK_EQ(result.config.storage.database_file, std::string("other.db"));
    CHECK_EQ(result.config.storage.retention_days, 30);
    CHECK_EQ(result.config.lookup.rows_shown, std::size_t{20});
    CHECK_EQ(result.config.rollback.confirm_threshold, std::size_t{0});
    CHECK_EQ(result.config.rollback.tick_budget_ms, 5);
    CHECK(result.config.experimental.suspect_player_for_explosions);
    CHECK_EQ(result.config.experimental.suspect_radius, 16);
}

TEST(wrongValuesFallBackToDefaultsWithAWarning)
{
    const auto result = parseConfig(R"(
[logging]
block_changes = "yes"
[storage]
flush_interval_seconds = 0
retention_days = -1
[lookup]
rows_shown = 1000
max_radius = 2.5
)");
    CHECK(result.ok());
    CHECK(result.config == PluginConfig{});
    CHECK_EQ(result.warnings.size(), std::size_t{5});
    CHECK(mentions(result.warnings, "logging.block_changes"));
    CHECK(mentions(result.warnings, "lookup.rows_shown"));
}

TEST(typosAreReported)
{
    const auto result = parseConfig("[logging]\nblok_changes = false\n[storrage]\nx = 1\n");
    CHECK(mentions(result.warnings, "logging.blok_changes"));
    CHECK(mentions(result.warnings, "storrage"));
    CHECK(result.config.sources.block_changes);
}

TEST(sectionsThatAreNotTablesAreReported)
{
    const auto result = parseConfig("logging = 5\n");
    CHECK(result.ok());
    CHECK(mentions(result.warnings, "[logging]"));
}

TEST(invalidTomlIsAnErrorWithTheLine)
{
    const auto result = parseConfig("[logging]\nblock_changes = tru\n");
    CHECK(!result.ok());
    CHECK(result.error.find("line 2") != std::string::npos);
}

TEST(databaseFileCannotLeaveTheDataFolder)
{
    for (const char *name : {"../log.db", "a/b.db", "a\\\\b.db", ""}) {
        const auto result = parseConfig(std::string("[storage]\ndatabase_file = \"") + name + "\"\n");
        CHECK(result.ok());
        CHECK_EQ(result.config.storage.database_file, std::string("log.db"));
        CHECK(!result.warnings.empty());
    }
}

TEST(badDimensionsAreSkippedAndAllBadMeansEverything)
{
    const auto some = parseConfig("[filters]\ndimensions = [\"end\", \"mars\"]\n");
    CHECK_EQ(some.config.filters.dimensions.size(), std::size_t{1});
    CHECK(mentions(some.warnings, "mars"));

    const auto none = parseConfig("[filters]\ndimensions = [\"mars\"]\n");
    CHECK_EQ(none.config.filters.dimensions.size(), std::size_t{3});

    const auto empty = parseConfig("[filters]\ndimensions = []\n");
    CHECK(empty.config.filters.dimensions.empty()); // written on purpose: log nothing
}

TEST(bufferLimitIsAtLeastTheFlushThreshold)
{
    const auto result = parseConfig("[storage]\nflush_threshold = 50000\nmax_buffered_records = 2000\n");
    CHECK_EQ(result.config.storage.max_buffered_records, std::size_t{50000});
    CHECK(mentions(result.warnings, "max_buffered_records"));
}

TEST(restartOptionsAreTheOnesFixedAtStartup)
{
    PluginConfig running;
    PluginConfig wanted;
    wanted.lookup.max_radius = 10;      // applies live
    wanted.filters.ignore_mobs = {"x"}; // applies live
    wanted.storage.retention_days = 3;  // applies live
    CHECK(basic_protect::optionsNeedingRestart(running, wanted).empty());

    wanted.sources.mob_spawns = true;
    wanted.storage.flush_interval_seconds = 9;
    const auto changed = basic_protect::optionsNeedingRestart(running, wanted);
    CHECK_EQ(changed.size(), std::size_t{2});
    CHECK_EQ(changed[0], std::string("logging.mob_spawns"));
}

TEST(aReloadKeepsTheOptionsThatNeedARestart)
{
    PluginConfig running;
    PluginConfig wanted;
    wanted.sources.mob_spawns = true;
    wanted.storage.database_file = "new.db";
    wanted.lookup.max_radius = 10;
    const PluginConfig applied = basic_protect::withRestartOptionsKept(running, wanted);
    CHECK(!applied.sources.mob_spawns);
    CHECK_EQ(applied.storage.database_file, std::string("log.db"));
    CHECK_EQ(applied.lookup.max_radius, 10);
    CHECK(basic_protect::optionsNeedingRestart(running, applied).empty());
}
