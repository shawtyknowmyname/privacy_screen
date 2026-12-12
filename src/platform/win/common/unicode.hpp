// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <string>
#include <string_view>

namespace privacy_screen::win {

/// Converts UTF-8 to the UTF-16 Windows APIs take. Invalid sequences become U+FFFD. Returns an
/// empty string if the conversion fails, including for input longer than `INT_MAX` bytes.
[[nodiscard]] std::wstring utf8_to_wide(std::string_view text);

/// Converts UTF-16 from Windows APIs to UTF-8. Unpaired surrogates become U+FFFD. Returns an
/// empty string if the conversion fails, including for input longer than `INT_MAX` characters.
[[nodiscard]] std::string wide_to_utf8(std::wstring_view text);

} // namespace privacy_screen::win
