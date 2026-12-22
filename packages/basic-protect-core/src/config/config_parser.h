/// @file config_parser.h
/// Reads config.toml. A wrong value never stops the server: it is replaced by its default and reported as a warning.
/// Only a file that is not valid TOML at all is an error.

#pragma once

#include "config/plugin_config.h"

#include <string>
#include <string_view>
#include <vector>

namespace basic_protect {

/// The newest config format this build understands.
inline constexpr int kConfigVersion = 1;

struct ConfigResult {
    PluginConfig config;
    std::vector<std::string> warnings; ///< one line each, fit to show an admin
    std::string error;                 ///< empty unless the text is not valid TOML

    [[nodiscard]] bool ok() const
    {
        return error.empty();
    }
};

[[nodiscard]] ConfigResult parseConfig(std::string_view text);

/// The text of a fresh config.toml: every option with its default and a comment. Parsing it gives PluginConfig{}.
[[nodiscard]] std::string defaultConfigText();

/// The options that differ between two configs and only take effect after a server restart.
[[nodiscard]] std::vector<std::string> optionsNeedingRestart(const PluginConfig &running, const PluginConfig &wanted);

/// What a reload should apply: `wanted`, except that the options needing a restart keep their running values, so
/// nothing is half-changed.
[[nodiscard]] PluginConfig withRestartOptionsKept(const PluginConfig &running, PluginConfig wanted);

} // namespace basic_protect
