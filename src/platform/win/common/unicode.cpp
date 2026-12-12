// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/common/unicode.hpp"

#include <windows.h>

#include <climits>
#include <cstddef>

namespace privacy_screen::win {

namespace {

// The conversion APIs take `int` lengths.
constexpr bool fits_in_int(std::size_t length) noexcept {
    return length <= static_cast<std::size_t>(INT_MAX);
}

} // namespace

std::wstring utf8_to_wide(std::string_view text) {
    if (text.empty() || !fits_in_int(text.size())) {
        return {};
    }
    const int length = static_cast<int>(text.size());
    const int needed = MultiByteToWideChar(CP_UTF8, 0, text.data(), length, nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring out(static_cast<std::size_t>(needed), L'\0');
    if (MultiByteToWideChar(CP_UTF8, 0, text.data(), length, out.data(), needed) != needed) {
        return {};
    }
    return out;
}

std::string wide_to_utf8(std::wstring_view text) {
    if (text.empty() || !fits_in_int(text.size())) {
        return {};
    }
    const int length = static_cast<int>(text.size());
    const int needed =
        WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(needed), '\0');
    if (WideCharToMultiByte(CP_UTF8, 0, text.data(), length, out.data(), needed, nullptr, nullptr)
        != needed) {
        return {};
    }
    return out;
}

} // namespace privacy_screen::win
