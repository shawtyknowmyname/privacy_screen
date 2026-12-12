// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "app/composition_root.hpp"

#include "core/domain/system_event.hpp"
#include "core/domain/trigger.hpp"
#include "core/logging/log.hpp"
#include "product_info.h"

#include <format>
#include <string>
#include <string_view>

namespace privacy_screen::app {

composition_root::composition_root(HWND owner, HICON app_icon)
    : owner_(owner),
      app_icon_(app_icon),
      screen_(&brightness_, &overlay_),
      process_detector_(settings_store_.current().auto_detect.processes),
      tray_(owner, app_icon),
      notifier_(&tray_),
      hotkeys_(owner),
      privacy_({.screen    = &screen_,
                .detector  = &detector_,
                .notifier  = &notifier_,
                .tray      = &tray_,
                .indicator = &indicator_},
               settings_store_.current()) {
    // Specific detectors go first so that `last_evidence` names the tool rather than a generic
    // watchlist match.
    detector_.add(&rdp_detector_);
    detector_.add(&anydesk_detector_);
    detector_.add(&rustdesk_detector_);
    detector_.add(&teamviewer_detector_);
    detector_.add(&process_detector_);
}

bool composition_root::bootstrap() {
    auto initial = privacy_.current_settings();
    // The scheduled task decides whether the app starts with Windows; the registry holds a copy
    // that a failed save can leave stale.
    initial.startup.start_with_windows = win::startup::autostart::is_enabled();
    indicator_.set_enabled(initial.indicator.enabled);
    privacy_.update_settings(initial);

    if (!tray_.install([this](core::tray_command command) { on_tray_command(command); })) {
        return false;
    }

    const auto toggle_result = hotkeys_.register_hotkey(
        win::hotkey::hotkey_service::toggle_id, MOD_CONTROL | MOD_ALT, 'B', [this]() {
            privacy_.toggle(core::trigger::hotkey, core::privacy_mode_controller::clock::now());
        });

    if (toggle_result != win::hotkey::hotkey_service::register_result::ok) {
        const wchar_t* body = nullptr;
        switch (toggle_result) {
            case win::hotkey::hotkey_service::register_result::already_registered:
                body = L"The hotkey Ctrl + Alt + B is already owned by another "
                       L"application. Use the tray icon to activate privacy "
                       L"mode until that application is closed or rebound.";
                break;
            default:
                body = L"The hotkey Ctrl + Alt + B could not be registered. "
                       L"Use the tray icon to activate privacy mode.";
                break;
        }
        MessageBoxW(owner_, body, PRIVACY_SCREEN_DISPLAY_NAME_W, MB_OK | MB_ICONWARNING);
    }

    booted_ = true;
    return true;
}

void composition_root::on_tick() noexcept {
    if (!booted_) {
        return;
    }
    privacy_.tick(core::privacy_mode_controller::clock::now());

    // A DWM restart or a display change resets the overlay's bounds, flags and capture exclusion.
    screen_.refresh();
}

void composition_root::on_hotkey(std::uint16_t id) noexcept {
    hotkeys_.dispatch(id);
}

void composition_root::on_tray_message(WPARAM wparam, LPARAM lparam) noexcept {
    tray_.on_tray_message(wparam, lparam);
}

bool composition_root::on_menu_command(UINT command_id) noexcept {
    return tray_.on_menu_command(command_id);
}

void composition_root::on_taskbar_created() noexcept {
    if (!booted_) {
        return;
    }
    tray_.on_taskbar_created();
}

void composition_root::on_system_event(core::system_event event) noexcept {
    core::logging::info("System event: {}", core::to_string(event));
    if (event != core::system_event::session_ending) {
        return;
    }
    // Windows may terminate the process as soon as the message is answered, without a
    // `WM_DESTROY`, and a dimmed backlight would outlive the session. Restart Manager sends the
    // same message when it closes the app for an update and expects it to exit.
    on_shutdown();
    PostMessageW(owner_, WM_CLOSE, 0, 0);
}

void composition_root::on_shutdown() noexcept {
    if (!booted_) {
        return;
    }
    // Cleared first because restoring the brightness is a COM call that pumps messages, and a tick
    // handled during it must not drive the session again.
    booted_ = false;

    // `panic()` restores the display synchronously, so the backlight is never left dimmed.
    privacy_.panic();
    hotkeys_.unregister_hotkey(win::hotkey::hotkey_service::toggle_id);
    tray_.remove();
}

void composition_root::on_tray_command(core::tray_command command) noexcept {
    switch (command) {
        case core::tray_command::toggle_privacy_mode:
            privacy_.toggle(core::trigger::tray_menu, core::privacy_mode_controller::clock::now());
            return;
        case core::tray_command::toggle_auto_detect:
            toggle_auto_detect();
            return;
        case core::tray_command::toggle_status_badge:
            toggle_status_badge();
            return;
        case core::tray_command::toggle_start_with_windows:
            toggle_start_with_windows();
            return;
        case core::tray_command::open_settings:
            open_settings();
            return;
        case core::tray_command::show_about:
            show_about();
            return;
        case core::tray_command::quit:
            PostMessageW(owner_, WM_CLOSE, 0, 0);
            return;
    }
}

void composition_root::toggle_auto_detect() noexcept {
    auto       settings   = privacy_.current_settings();
    const bool turning_on = settings.mode != core::operation_mode::auto_remote;
    settings.mode = turning_on ? core::operation_mode::auto_remote : core::operation_mode::manual;
    if (!apply_settings(settings)) {
        notify(notice::setting_not_saved);
        return;
    }
    notify(turning_on ? notice::auto_detect_on : notice::auto_detect_off);
}

void composition_root::toggle_status_badge() noexcept {
    auto settings              = privacy_.current_settings();
    settings.indicator.enabled = !settings.indicator.enabled;
    if (!apply_settings(settings)) {
        notify(notice::setting_not_saved);
    }
}

void composition_root::toggle_start_with_windows() noexcept {
    const bool enable = !win::startup::autostart::is_enabled();
    if (!win::startup::autostart::set_enabled(enable)) {
        core::logging::warning("Start with Windows could not be {}",
                               enable ? "enabled" : "disabled");
        notify(notice::start_with_windows_failed);
        return;
    }
    auto settings                       = privacy_.current_settings();
    settings.startup.start_with_windows = enable;
    // The scheduled task already changed, and the next start reads it rather than the registry,
    // so a failed save is not worth a notification.
    (void)apply_settings(settings);
    notify(enable ? notice::start_with_windows_on : notice::start_with_windows_off);
}

void composition_root::open_settings() noexcept {
    const auto result =
        win::settings::settings_dialog::show(owner_, app_icon_, privacy_.current_settings());
    if (!result.has_value()) {
        return;
    }
    notify(apply_settings(*result) ? notice::settings_saved : notice::settings_not_saved);
}

void composition_root::show_about() const noexcept {
    constexpr std::wstring_view name = PRIVACY_SCREEN_DISPLAY_NAME_W;

    const std::wstring text = std::format(
        L"{} {}\n\n"
        L"One-way display privacy for the host of a remote desktop session on Windows.\n\n"
        L"Copyright 2026 shawtyknowmyname\n"
        L"Licensed under the Apache License, Version 2.0\n\n"
        L"https://github.com/shawtyknowmyname/privacy_screen",
        name, PRIVACY_SCREEN_VERSION_STRING_W);
    const std::wstring title = std::format(L"About {}", name);
    MessageBoxW(owner_, text.c_str(), title.c_str(), MB_OK | MB_ICONINFORMATION);
}

bool composition_root::apply_settings(const core::settings& updated) noexcept {
    const auto before = privacy_.current_settings().mode;
    const bool saved  = settings_store_.update(updated);
    if (!saved) {
        core::logging::warning("Settings could not be saved to the registry");
    }

    process_detector_.set_watched(updated.auto_detect.processes);
    indicator_.set_enabled(updated.indicator.enabled);
    privacy_.update_settings(updated);
    tear_down_if_orphaned_after_mode_switch(before, updated.mode);

    // Enabling the badge does not show it by itself.
    if (updated.indicator.enabled && privacy_.current_state() == core::session_state::active) {
        indicator_.show(core::session_state::active);
    }
    return saved;
}

void composition_root::notify(notice what) noexcept {
    notifier_.show(core::presentation::notification_for(what));
}

void composition_root::tear_down_if_orphaned_after_mode_switch(
    core::operation_mode before, core::operation_mode after) noexcept {
    if (before == after) {
        return;
    }
    const auto state = privacy_.current_state();
    if (state != core::session_state::arming && state != core::session_state::active) {
        return;
    }

    // `update_settings` clears the policy's record of an overlay it raised, so after a switch away
    // from `auto_remote` or `always_on` nothing would ever take that overlay down. A switch to
    // `always_on` keeps it, since that mode wants it up anyway.
    using mode                 = core::operation_mode;
    const bool was_policy      = (before == mode::auto_remote) || (before == mode::always_on);
    const bool new_can_restore = (after == mode::always_on);
    if (was_policy && !new_can_restore) {
        privacy_.request_deactivate(core::trigger::tray_menu,
                                    core::privacy_mode_controller::clock::now());
    }
}

} // namespace privacy_screen::app
