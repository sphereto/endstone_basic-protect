#include "query/query_parser.h"

#include "logging/ascii_lowercase.h"
#include "query/time_span.h"

#include <algorithm>
#include <charconv>
#include <set>

namespace basic_protect {

namespace {

constexpr std::size_t kMaxValuesPerOption = 100;
constexpr std::size_t kMaxValueLength = 128;
constexpr std::int32_t kLargestParsedRadius = 1'000'000;

bool isSpace(char letter)
{
    return letter == ' ' || letter == '\t' || letter == '\n' || letter == '\r';
}

bool isComma(char letter)
{
    return letter == ',';
}

// Splits on a delimiter that is not inside double quotes. Empty parts are dropped. The quotes stay in the parts.
// Returns false when a quote is never closed.
bool splitOutsideQuotes(std::string_view text, bool (*is_delimiter)(char), std::vector<std::string_view> &parts)
{
    bool in_quotes = false;
    std::size_t start = 0;
    for (std::size_t i = 0; i <= text.size(); ++i) {
        const bool at_end = i == text.size();
        if (!at_end && text[i] == '"') {
            in_quotes = !in_quotes;
        }
        if (at_end || (!in_quotes && is_delimiter(text[i]))) {
            if (i > start) {
                parts.push_back(text.substr(start, i - start));
            }
            start = i + 1;
        }
    }
    return !in_quotes;
}

std::string withoutQuotes(std::string_view text)
{
    std::string result;
    for (const char letter : text) {
        if (letter != '"') {
            result.push_back(letter);
        }
    }
    return result;
}

// "stone" -> "minecraft:stone"; names that already have a namespace are only lowercased.
std::string normalizeType(std::string_view name)
{
    std::string lowered = asciiLowercase(name);
    if (lowered.find(':') == std::string::npos) {
        lowered.insert(0, "minecraft:");
    }
    return lowered;
}

ParseResult fail(std::string message)
{
    ParseResult result;
    result.error = std::move(message);
    return result;
}

} // namespace

std::optional<Dimension> parseDimension(std::string_view text)
{
    std::string word = asciiLowercase(text);
    if (word.starts_with("minecraft:")) {
        word.erase(0, std::string_view("minecraft:").size());
    }
    if (word == "overworld") {
        return Dimension::Overworld;
    }
    if (word == "nether") {
        return Dimension::Nether;
    }
    if (word == "end" || word == "the_end") {
        return Dimension::End;
    }
    return std::nullopt;
}

ParseResult parseQuery(std::string_view text)
{
    std::vector<std::string_view> tokens;
    if (!splitOutsideQuotes(text, isSpace, tokens)) {
        return fail("A quote (\") was opened but never closed.");
    }

    ParseResult result;
    QuerySpec &spec = result.spec;
    std::set<char> seen;

    for (const std::string_view token : tokens) {
        const std::size_t colon = token.find(':');
        if (colon == std::string_view::npos || colon == 0) {
            return fail("Expected an option like u:Steve or t:3d, but got '" + std::string(token) + "'.");
        }
        const std::string key = asciiLowercase(token.substr(0, colon));
        const std::string_view raw_value = token.substr(colon + 1);

        if (key.size() != 1 || std::string_view("utraied").find(key[0]) == std::string_view::npos) {
            return fail("Unknown option '" + key + ":'. Use u: t: r: a: i: e: or d:.");
        }
        if (!seen.insert(key[0]).second) {
            return fail("The option '" + key + ":' was given twice.");
        }

        std::vector<std::string_view> raw_values;
        if (!splitOutsideQuotes(raw_value, isComma, raw_values) || raw_values.empty()) {
            return fail("The option '" + key + ":' needs a value.");
        }
        if (raw_values.size() > kMaxValuesPerOption) {
            return fail("The option '" + key + ":' has too many values (the limit is " +
                        std::to_string(kMaxValuesPerOption) + ").");
        }
        std::vector<std::string> values;
        for (const std::string_view raw : raw_values) {
            std::string value = withoutQuotes(raw);
            if (value.empty()) {
                return fail("The option '" + key + ":' needs a value.");
            }
            if (value.size() > kMaxValueLength) {
                return fail("A value for '" + key + ":' is too long.");
            }
            values.push_back(std::move(value));
        }

        switch (key[0]) {
        case 'u':
            spec.users = std::move(values);
            break;
        case 't': {
            if (values.size() != 1) {
                return fail("The option 't:' takes one value, like t:3d2h.");
            }
            const auto seconds = parseTimeSpan(values[0]);
            if (!seconds) {
                return fail("Cannot read the time '" + values[0] +
                            "'. Use units w, d, h, m, s, for example t:3d2h30m (at most 10 years).");
            }
            spec.seconds_ago = seconds;
            break;
        }
        case 'r': {
            if (values.size() != 1) {
                return fail("The option 'r:' takes one value, like r:20.");
            }
            std::int32_t radius = 0;
            const char *first = values[0].data();
            const char *last = first + values[0].size();
            const auto parsed = std::from_chars(first, last, radius);
            if (parsed.ec != std::errc{} || parsed.ptr != last || radius < 1 || radius > kLargestParsedRadius) {
                return fail("The radius '" + values[0] + "' must be a whole number from 1 to " +
                            std::to_string(kLargestParsedRadius) + ".");
            }
            spec.radius = radius;
            break;
        }
        case 'a':
            for (const std::string &value : values) {
                const std::vector<LogAction> actions = parseActions(value);
                if (actions.empty()) {
                    return fail("Unknown action '" + value + "'.");
                }
                for (const LogAction action : actions) {
                    if (std::find(spec.actions.begin(), spec.actions.end(), action) == spec.actions.end()) {
                        spec.actions.push_back(action);
                    }
                }
            }
            break;
        case 'i':
            for (const std::string &value : values) {
                spec.include_types.push_back(normalizeType(value));
            }
            break;
        case 'e':
            for (const std::string &value : values) {
                spec.exclude_types.push_back(normalizeType(value));
            }
            break;
        case 'd': {
            if (values.size() != 1) {
                return fail("The option 'd:' takes one value: overworld, nether or end.");
            }
            const auto dimension = parseDimension(values[0]);
            if (!dimension) {
                return fail("Unknown dimension '" + values[0] + "'. Use overworld, nether or end.");
            }
            spec.dimension = dimension;
            break;
        }
        default:
            break; // unreachable: the key was checked above
        }
    }
    return result;
}

} // namespace basic_protect
