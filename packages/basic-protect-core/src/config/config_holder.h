/// @file config_holder.h
/// The running configuration: reads config.toml from the data folder (writing a commented default the first time) and
/// swaps in new values on /bp reload. Main thread only. Do not keep references across a reload.

#pragma once

#include "config/plugin_config.h"
#include "config/record_filter.h"

#include <filesystem>
#include <string>
#include <vector>

namespace basic_protect {

struct ConfigReport {
    std::vector<std::string> warnings;
    std::vector<std::string> restart_needed; ///< changed options that wait for a restart (reload only)
    std::string error;                       ///< set when nothing was applied

    [[nodiscard]] bool ok() const
    {
        return error.empty();
    }
};

class ConfigHolder {
public:
    explicit ConfigHolder(std::filesystem::path file);

    /// First read, at startup.
    [[nodiscard]] ConfigReport load();
    /// Later reads. On an error the running configuration stays as it was.
    [[nodiscard]] ConfigReport reload();

    [[nodiscard]] const PluginConfig &config() const
    {
        return config_;
    }
    [[nodiscard]] const RecordFilter &filter() const
    {
        return filter_;
    }

private:
    [[nodiscard]] ConfigReport read(PluginConfig &into) const;
    void apply(PluginConfig config);

    std::filesystem::path file_;
    PluginConfig config_;
    RecordFilter filter_{FilterConfig{}};
};

} // namespace basic_protect
