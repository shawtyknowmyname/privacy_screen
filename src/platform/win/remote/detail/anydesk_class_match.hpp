// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cwctype>
#include <string_view>

namespace privacy_screen::win::remote::detail {

/// Returns true when `cls` is a window-class string AnyDesk uses only
/// during a live incoming session. Matching is a case-insensitive
/// prefix check against `ad_watermark`; the hash suffix
/// (`ad_watermark#48`, `#49`, ...) rotates per session and is
/// deliberately not part of the match.
inline bool is_anydesk_session_class(std::wstring_view cls) noexcept {
    constexpr std::wstring_view prefix{L"ad_watermark"};
    if (cls.size() < prefix.size()) {
        return false;
    }
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        if (std::towlower(cls[i]) != std::towlower(prefix[i])) {
            return false;
        }
    }
    return true;
}

} // namespace privacy_screen::win::remote::detail
