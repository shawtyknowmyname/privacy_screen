// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/presentation/views.hpp"

#include <functional>

namespace privacy_screen::core::ports {

/// Tray icon and its context menu. It shows the view it is given and reports the command the user
/// picks.
class tray_ui {
public:
    /// Called from a window message, so it must not throw.
    using command_handler = std::function<void(tray_command)>;

    tray_ui()                          = default;
    tray_ui(const tray_ui&)            = delete;
    tray_ui(tray_ui&&)                 = delete;
    tray_ui& operator=(const tray_ui&) = delete;
    tray_ui& operator=(tray_ui&&)      = delete;
    virtual ~tray_ui()                 = default;

    virtual bool install(command_handler on_command) = 0;
    virtual void remove() noexcept                   = 0;

    /// The tooltip changes at once, the menu the next time it opens.
    virtual void render(const tray_view& view) noexcept = 0;
};

} // namespace privacy_screen::core::ports
