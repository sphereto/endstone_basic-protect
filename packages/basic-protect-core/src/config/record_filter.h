/// @file record_filter.h
/// Answers "should this be left out of the log?" from the [filters] section. No Endstone dependency.

#pragma once

#include "config/plugin_config.h"
#include "logging/chunk_key.h"

#include <array>
#include <functional>
#include <set>
#include <string>
#include <string_view>

namespace basic_protect {

class RecordFilter {
public:
    explicit RecordFilter(const FilterConfig &config);

    [[nodiscard]] bool dimensionLogged(Dimension dimension) const;
    /// Case-insensitive.
    [[nodiscard]] bool playerIgnored(std::string_view name) const;
    /// `type` is the game's id, such as "minecraft:stone".
    [[nodiscard]] bool blockIgnored(std::string_view type) const;
    [[nodiscard]] bool mobIgnored(std::string_view type) const;

private:
    std::array<bool, 3> dimensions_{};
    std::set<std::string, std::less<>> players_;
    std::set<std::string, std::less<>> blocks_;
    std::set<std::string, std::less<>> mobs_;
};

} // namespace basic_protect
