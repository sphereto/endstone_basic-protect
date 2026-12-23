#include "config/config_holder.h"
#include "test_framework.h"

#include <filesystem>
#include <fstream>
#include <iterator>

using basic_protect::ConfigHolder;
using basic_protect::PluginConfig;

namespace {

// A fresh, not yet existing data folder.
std::filesystem::path freshFolder(const std::string &name)
{
    const auto folder = std::filesystem::temp_directory_path() / ("basic_protect_config_" + name);
    std::filesystem::remove_all(folder);
    return folder;
}

void writeFile(const std::filesystem::path &path, const std::string &text)
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream << text;
}

// The stream is closed when this returns: Windows cannot delete a file that is still open.
std::string readFile(const std::filesystem::path &path)
{
    std::ifstream stream(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
}

} // namespace

TEST(firstLoadWritesACommentedDefaultFile)
{
    const auto folder = freshFolder("first");
    ConfigHolder holder(folder / "config.toml");
    const auto report = holder.load();
    CHECK(report.ok());
    CHECK(report.warnings.empty());
    CHECK(std::filesystem::exists(folder / "config.toml"));
    CHECK(holder.config() == PluginConfig{});
    std::filesystem::remove_all(folder);
}

TEST(anExistingFileIsNeverOverwritten)
{
    const auto folder = freshFolder("existing");
    std::filesystem::create_directories(folder);
    writeFile(folder / "config.toml", "[lookup]\nmax_radius = 7\n");
    ConfigHolder holder(folder / "config.toml");
    CHECK(holder.load().ok());
    CHECK_EQ(holder.config().lookup.max_radius, 7);
    CHECK_EQ(readFile(folder / "config.toml"), std::string("[lookup]\nmax_radius = 7\n"));
    std::filesystem::remove_all(folder);
}

TEST(reloadAppliesLiveOptionsAndHoldsBackRestartOnes)
{
    const auto folder = freshFolder("reload");
    ConfigHolder holder(folder / "config.toml");
    CHECK(holder.load().ok());

    writeFile(folder / "config.toml", "[logging]\nmob_spawns = true\n[filters]\nignore_blocks = [\"stone\"]\n");
    const auto report = holder.reload();
    CHECK(report.ok());
    CHECK_EQ(report.restart_needed.size(), std::size_t{1});
    CHECK(!holder.config().sources.mob_spawns);
    CHECK(holder.filter().blockIgnored("minecraft:stone"));
    std::filesystem::remove_all(folder);
}

TEST(aBrokenFileOnReloadChangesNothing)
{
    const auto folder = freshFolder("broken");
    std::filesystem::create_directories(folder);
    writeFile(folder / "config.toml", "[lookup]\nmax_radius = 7\n[filters]\nignore_players = [\"Alex\"]\n");
    ConfigHolder holder(folder / "config.toml");
    CHECK(holder.load().ok());

    writeFile(folder / "config.toml", "[lookup\nmax_radius = 9\n");
    const auto report = holder.reload();
    CHECK(!report.ok());
    CHECK_EQ(holder.config().lookup.max_radius, 7);
    CHECK(holder.filter().playerIgnored("alex"));
    std::filesystem::remove_all(folder);
}
