// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <algorithm>
#include <string_view>

namespace privacy_screen::core {

[[nodiscard]] constexpr char ascii_lower(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

/// Equal when only the case of ASCII letters differs, which covers the executable names and window
/// classes of the tools the app looks for.
[[nodiscard]] constexpr bool equal_ignoring_ascii_case(std::string_view a,
                                                       std::string_view b) noexcept {
    return std::ranges::equal(a, b, {}, ascii_lower, ascii_lower);
}

} // namespace privacy_screen::core
