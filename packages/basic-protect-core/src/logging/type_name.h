/// @file type_name.h
/// Block, mob and item type names as typed by people, brought to the form the game uses.

#pragma once

#include <string>
#include <string_view>

namespace basic_protect {

/// Lowercases and adds the "minecraft:" namespace when there is none: "Stone" -> "minecraft:stone".
[[nodiscard]] std::string normalizeTypeName(std::string_view name);

} // namespace basic_protect
