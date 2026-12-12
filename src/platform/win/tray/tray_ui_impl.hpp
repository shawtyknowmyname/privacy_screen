// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/tray_ui.hpp"

#include <windows.h>
#include <shellapi.h>

#include <string_view>

namespace privacy_screen::win::tray {

/// The tray icon through `Shell_NotifyIconW`. The owning window passes the `wm_tray_icon`
/// callbacks to `on_tray_message` and the menu's `WM_COMMAND` ids to `on_menu_command`.
class tray_ui_impl final : public core::ports::tray_ui {
public:
    static constexpr UINT wm_tray_icon = WM_APP + 1;
    static constexpr UINT tray_uid     = 1;

    using shell_notify_fn = BOOL(WINAPI*)(DWORD message, PNOTIFYICONDATAW data);

    /// `icon` must stay valid while the tray icon is shown. `notify` stands in for
    /// `Shell_NotifyIconW` in tests.
    tray_ui_impl(HWND owner, HICON icon, shell_notify_fn notify = &Shell_NotifyIconW);
    ~tray_ui_impl() override;

    tray_ui_impl(const tray_ui_impl&)            = delete;
    tray_ui_impl(tray_ui_impl&&)                 = delete;
    tray_ui_impl& operator=(const tray_ui_impl&) = delete;
    tray_ui_impl& operator=(tray_ui_impl&&)      = delete;

    bool install(command_handler on_command) override;
    void remove() noexcept override;
    void render(const core::tray_view& view) noexcept override;

    /// Shows a balloon from the icon. While the icon is not installed, the last balloon requested
    /// waits and shows once the icon is added.
    void show_balloon(std::string_view title, std::string_view body) noexcept;

    /// Opens the context menu when the icon asks for it. `wparam` and `lparam` are those of the
    /// `wm_tray_icon` callback.
    void on_tray_message(WPARAM wparam, LPARAM lparam) noexcept;

    /// Runs the tray command behind a `WM_COMMAND` id. Returns false for an id outside the menu.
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

    /// Sends the balloon held in `nid_`; returns whether the shell took it.
    [[nodiscard]] bool send_balloon() noexcept;

    void show_context_menu(POINT anchor) noexcept;

    HWND            owner_;
    HICON           icon_;
    shell_notify_fn notify_;
    NOTIFYICONDATAW nid_{};
    command_handler on_command_;
    core::tray_view view_;
    bool            installed_       = false;
    bool            version_4_       = false;
    bool            balloon_pending_ = false;
};

} // namespace privacy_screen::win::tray
