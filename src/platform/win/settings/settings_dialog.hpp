// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "infra/config/config_store.hpp"

#include <windows.h>

#include <optional>

namespace privacy_screen::win::settings {

/// Modal settings dialog. Blocks on a nested message pump and
/// returns the edited settings on OK, or `nullopt` on Cancel. The
/// hotkey chord is hardcoded and is not configurable here.
class settings_dialog {
public:
    /// Blocks on a nested message pump until the dialog is dismissed.
    /// Reuses the caller's thread, so it must be called from the
    /// same thread that owns the message loop.
    [[nodiscard]] static std::optional<infra::config::settings>
    show(HWND owner, const infra::config::settings& initial);
};

} // namespace privacy_screen::win::settings
