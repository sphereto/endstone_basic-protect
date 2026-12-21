/// @file ascii_lowercase.h
/// Case folding for the plain ASCII names used in commands and block ids.

#pragma once

#include <string>
#include <string_view>

namespace basic_protect {

/// Lowercases A-Z only. Other bytes (including UTF-8) are left untouched.
[[nodiscard]] std::string asciiLowercase(std::string_view text);

} // namespace basic_protect
