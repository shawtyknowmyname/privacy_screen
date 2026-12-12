// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <expected>

namespace privacy_screen::win {

/// Registers `window_class`, or does nothing if this process has already registered a class with
/// the same name.
[[nodiscard]] std::expected<void, HRESULT>
register_window_class(const WNDCLASSEXW& window_class) noexcept;

} // namespace privacy_screen::win
