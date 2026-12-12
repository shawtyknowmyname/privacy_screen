// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/tray_ui.hpp"

#include <windows.h>
#include <shellapi.h>

#include <string_view>

namespace privacy_screen::win::tray {

/// Shell_NotifyIcon-based tray. The owning window passes the `wm_tray_icon` callbacks to
/// `on_tray_message` and the menu's WM_COMMAND ids to `on_menu_command`.
class tray_ui_impl final : public core::ports::tray_ui {
public:
    static constexpr UINT wm_tray_icon = WM_APP + 1;
    static constexpr UINT tray_uid     = 1;

    /// `icon` must stay valid while the tray icon is shown.
    tray_ui_impl(HWND owner, HICON icon);
    ~tray_ui_impl() override;

    tray_ui_impl(const tray_ui_impl&)            = delete;
    tray_ui_impl(tray_ui_impl&&)                 = delete;
    tray_ui_impl& operator=(const tray_ui_impl&) = delete;
    tray_ui_impl& operator=(tray_ui_impl&&)      = delete;

    bool install(command_handler on_command) override;
    void remove() noexcept override;
    void render(const core::tray_view& view) noexcept override;

    /// Shows a balloon from the icon. Does nothing while the icon is not installed.
    void show_balloon(std::string_view title, std::string_view body) noexcept;

    /// Opens the context menu when the icon asks for it. `wparam` and `lparam` are those of the
    /// `wm_tray_icon` callback.
    void on_tray_message(WPARAM wparam, LPARAM lparam) noexcept;

    /// Dispatches a WM_COMMAND id from the tray menu range; true if handled.
    bool on_menu_command(UINT command_id) noexcept;

    /// Adds the icon again, after Explorer broadcasts "TaskbarCreated" or to retry a failed
    /// `install`. Returns whether the icon is shown.
    bool reinstall() noexcept;

    [[nodiscard]] bool is_installed() const noexcept {
        return installed_;
    }

private:
    static constexpr UINT first_command_id = 1001;

    [[nodiscard]] bool add_icon() noexcept;

    void show_context_menu(POINT anchor) noexcept;

    HWND            owner_;
    HICON           icon_;
    NOTIFYICONDATAW nid_{};
    command_handler on_command_;
    core::tray_view view_;
    bool            installed_ = false;
    bool            version_4_ = false;
};

} // namespace privacy_screen::win::tray
