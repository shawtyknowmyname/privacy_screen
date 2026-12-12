// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <cstdint>
#include <format>

namespace privacy_screen::win {

/// The calling thread's last Win32 error as an `HRESULT`. Never `S_OK`, so an API that failed
/// without setting an error still reads as a failure.
[[nodiscard]] inline HRESULT last_error_hresult() noexcept {
    const DWORD code = GetLastError();
    return code == ERROR_SUCCESS ? E_FAIL : HRESULT_FROM_WIN32(code);
}

/// Formats as `0x80070005`, the form error lookup tools and documentation use.
struct hresult_text {
    HRESULT value;
};

} // namespace privacy_screen::win

template <>
struct std::formatter<privacy_screen::win::hresult_text, char> {
    constexpr auto parse(std::format_parse_context& context) {
        return context.begin();
    }

    auto format(const privacy_screen::win::hresult_text& error,
                std::format_context&                     context) const {
        return std::format_to(context.out(), "{:#010x}", static_cast<std::uint32_t>(error.value));
    }
};
