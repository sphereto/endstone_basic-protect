/// @file cause_name.h
/// Names for things that act without being a player: explosions, mobs, fire. They start with '#' so they can never
/// collide with a player's name and are easy to type in filters (u:#tnt).

#pragma once

#include <string>
#include <string_view>

namespace basic_protect {

/// "minecraft:tnt" -> "#tnt", "Creeper" -> "#creeper". Any namespace before a colon is dropped and the rest is
/// lowercased. An empty name gives "#unknown".
[[nodiscard]] std::string causeName(std::string_view type);

} // namespace basic_protect
