/// @file time_span.h
/// Parses durations typed in commands, such as "3d2h30m" or "90m".

#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace basic_protect {

/// The longest span accepted, about ten years. It keeps the arithmetic far from overflow.
inline constexpr std::int64_t kMaxTimeSpanSeconds = 10LL * 365 * 24 * 3600;

/// Parses one or more `<number><unit>` parts with units w, d, h, m, s (case-insensitive), each unit at most once,
/// and returns the total in seconds. A bare number, an unknown unit, a zero total or a span above kMaxTimeSpanSeconds
/// gives nothing.
[[nodiscard]] std::optional<std::int64_t> parseTimeSpan(std::string_view text);

} // namespace basic_protect
