#include "logging/block_states.h"

#include <algorithm>
#include <charconv>
#include <set>

namespace basic_protect {

namespace {

void appendQuoted(std::string &out, std::string_view text)
{
    out.push_back('"');
    for (const char letter : text) {
        if (letter == '"' || letter == '\\') {
            out.push_back('\\');
        }
        out.push_back(letter);
    }
    out.push_back('"');
}

// Reads one value starting at `position`; moves `position` past it. Returns nothing when the value is malformed.
std::optional<std::variant<bool, std::string, int>> parseValue(std::string_view text, std::size_t &position)
{
    if (position >= text.size()) {
        return std::nullopt;
    }
    if (text[position] == '"') {
        std::string value;
        for (std::size_t i = position + 1; i < text.size(); ++i) {
            if (text[i] == '\\') {
                if (++i >= text.size()) {
                    return std::nullopt;
                }
                value.push_back(text[i]);
            }
            else if (text[i] == '"') {
                position = i + 1;
                return std::variant<bool, std::string, int>(std::move(value));
            }
            else {
                value.push_back(text[i]);
            }
        }
        return std::nullopt; // quote never closed
    }
    const std::size_t end = std::min(text.find(',', position), text.size());
    const std::string_view word = text.substr(position, end - position);
    position = end;
    if (word == "true") {
        return std::variant<bool, std::string, int>(true);
    }
    if (word == "false") {
        return std::variant<bool, std::string, int>(false);
    }
    int number = 0;
    const auto parsed = std::from_chars(word.data(), word.data() + word.size(), number);
    if (word.empty() || parsed.ec != std::errc{} || parsed.ptr != word.data() + word.size()) {
        return std::nullopt;
    }
    return std::variant<bool, std::string, int>(number);
}

} // namespace

std::string encodeBlockStates(std::vector<BlockStateValue> states)
{
    std::sort(states.begin(), states.end(), [](const BlockStateValue &a, const BlockStateValue &b) {
        return a.name < b.name;
    });
    std::string out;
    for (const BlockStateValue &state : states) {
        if (!out.empty()) {
            out.push_back(',');
        }
        out += state.name;
        out.push_back('=');
        if (const bool *flag = std::get_if<bool>(&state.value)) {
            out += *flag ? "true" : "false";
        }
        else if (const int *number = std::get_if<int>(&state.value)) {
            out += std::to_string(*number);
        }
        else {
            appendQuoted(out, std::get<std::string>(state.value));
        }
    }
    return out;
}

std::optional<std::vector<BlockStateValue>> parseBlockStates(std::string_view text)
{
    std::vector<BlockStateValue> states;
    std::set<std::string> seen;
    std::size_t position = 0;
    while (position < text.size()) {
        const std::size_t equals = text.find('=', position);
        if (equals == std::string_view::npos || equals == position) {
            return std::nullopt;
        }
        std::string name(text.substr(position, equals - position));
        if (name.find(',') != std::string::npos || !seen.insert(name).second) {
            return std::nullopt;
        }
        position = equals + 1;
        auto value = parseValue(text, position);
        if (!value) {
            return std::nullopt;
        }
        states.push_back(BlockStateValue{std::move(name), std::move(*value)});
        if (position < text.size()) {
            if (text[position] != ',') {
                return std::nullopt;
            }
            ++position;
            if (position >= text.size()) {
                return std::nullopt; // a trailing comma
            }
        }
    }
    return states;
}

} // namespace basic_protect
