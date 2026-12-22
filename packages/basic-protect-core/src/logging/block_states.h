/// @file block_states.h
/// Block states (the properties of a block, like facing=north) written as one canonical string, so they can be stored
/// as a single name id and read back exactly for a rollback. No Endstone dependency: the plugin converts Endstone's
/// state map to and from BlockStateValue.
///
/// Format: name=value pairs sorted by name and joined by commas. A value is true, false, a whole number, or a string
/// in double quotes (inside quotes, " and \ are escaped with a backslash). Example: facing="north",open=true,power=3

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace basic_protect {

struct BlockStateValue {
    std::string name;
    std::variant<bool, std::string, int> value;
};

/// Sorts by name and writes the canonical string. The same set of states always gives the same text.
[[nodiscard]] std::string encodeBlockStates(std::vector<BlockStateValue> states);

/// Reads the canonical string. Returns nothing for text that is not valid (a bad value, a missing '=', a repeated
/// name), so damaged database content never turns into a wrong block. Empty text means no states.
[[nodiscard]] std::optional<std::vector<BlockStateValue>> parseBlockStates(std::string_view text);

} // namespace basic_protect
