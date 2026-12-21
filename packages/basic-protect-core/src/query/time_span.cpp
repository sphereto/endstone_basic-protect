#include "query/time_span.h"

#include <array>

namespace basic_protect {

namespace {

// Returns the seconds in one unit, or 0 for a letter that is not a unit. `index` receives the unit's slot.
std::int64_t unitSeconds(char letter, std::size_t &index)
{
    switch (letter) {
    case 'w':
    case 'W':
        index = 0;
        return 7 * 24 * 3600;
    case 'd':
    case 'D':
        index = 1;
        return 24 * 3600;
    case 'h':
    case 'H':
        index = 2;
        return 3600;
    case 'm':
    case 'M':
        index = 3;
        return 60;
    case 's':
    case 'S':
        index = 4;
        return 1;
    default:
        return 0;
    }
}

} // namespace

std::optional<std::int64_t> parseTimeSpan(std::string_view text)
{
    if (text.empty()) {
        return std::nullopt;
    }
    std::array<bool, 5> used{};
    std::int64_t total = 0;
    std::size_t position = 0;
    while (position < text.size()) {
        const std::size_t digits_start = position;
        std::int64_t number = 0;
        while (position < text.size() && text[position] >= '0' && text[position] <= '9') {
            number = number * 10 + (text[position] - '0');
            if (number > kMaxTimeSpanSeconds) {
                return std::nullopt;
            }
            ++position;
        }
        if (position == digits_start || position >= text.size()) {
            return std::nullopt; // no digits, or digits without a unit
        }
        std::size_t unit_index = 0;
        const std::int64_t seconds_per_unit = unitSeconds(text[position], unit_index);
        ++position;
        if (seconds_per_unit == 0 || used[unit_index]) {
            return std::nullopt;
        }
        used[unit_index] = true;
        if (number > kMaxTimeSpanSeconds / seconds_per_unit) {
            return std::nullopt;
        }
        total += number * seconds_per_unit;
        if (total > kMaxTimeSpanSeconds) {
            return std::nullopt;
        }
    }
    if (total <= 0) {
        return std::nullopt;
    }
    return total;
}

} // namespace basic_protect
