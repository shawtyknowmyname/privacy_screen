// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/common/window_class.hpp"

#include "platform/win/common/hresult.hpp"

namespace privacy_screen::win {

std::expected<void, HRESULT> register_window_class(const WNDCLASSEXW& window_class) noexcept {
    if (RegisterClassExW(&window_class) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return std::unexpected(last_error_hresult());
    }
    return {};
}

} // namespace privacy_screen::win
