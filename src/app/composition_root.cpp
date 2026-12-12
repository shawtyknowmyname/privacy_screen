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
      hotkeys_(owner) {
    // Specific detectors go first so that `last_evidence` names the tool rather than a generic
    // watchlist match.
    detector_.add(&rdp_detector_);
    detector_.add(&anydesk_detector_);
    detector_.add(&rustdesk_detector_);
    detector_.add(&teamviewer_detector_);
    detector_.add(&process_detector_);
    core::blackout_session::dependencies deps{};
    deps.screen    = &screen_;
    deps.detector  = &detector_;
    deps.notifier  = &notifier_;
    deps.tray      = &tray_;
    deps.indicator = &indicator_;

    session_ = std::make_unique<core::blackout_session>(deps, settings_store_.current());
}

bool composition_root::bootstrap() {
    core::ports::tray_ui::bindings b{};
    b.activate_now = [this]() {
        if (session_->current_state() == core::session_state::idle
            || session_->current_state() == core::session_state::disarming) {
            session_->request_activate(core::trigger::tray_menu,
                                       core::blackout_session::clock::now());
        } else {
            session_->request_deactivate(core::trigger::tray_menu,
                                         core::blackout_session::clock::now());
        }
    };
    b.toggle_auto_detect = [this]() {
        auto       settings    = settings_store_.current();
        const auto before_mode = settings.mode;
        const bool was_auto    = before_mode == core::operation_mode::auto_remote;
        settings.mode = was_auto ? core::operation_mode::manual : core::operation_mode::auto_remote;
        const bool persisted = settings_store_.update(settings);
        session_->update_settings(settings);
        tray_.set_auto_detect_checked(!was_auto);
        tear_down_if_orphaned_after_mode_switch(before_mode, settings.mode);

        if (!persisted) {
            core::logging::warning("Operation mode could not be saved to the registry");
            notifier_.announce("Privacy Screen",
                               "Setting changed, but could not be saved to the registry. "
                               "It will revert on the next launch.");
        } else {
            notifier_.announce("Privacy Screen",
                               was_auto ? "Auto-detect disabled" : "Auto-detect enabled");
        }
    };
    b.toggle_status_indicator = [this]() {
        const bool was_enabled = indicator_.is_enabled();
        // Enabling does not show the badge by itself, so an active session needs an explicit
        // `show()`.
        indicator_.set_enabled(!was_enabled);
        tray_.set_status_indicator_checked(!was_enabled);
        if (!was_enabled && session_->current_state() == core::session_state::active) {
            indicator_.show(core::session_state::active);
        }
    };
    b.toggle_start_with_windows = [this]() {
        const bool was_enabled = win::startup::autostart::is_enabled();
        const bool ok          = win::startup::autostart::set_enabled(!was_enabled);
        if (ok) {
            tray_.set_start_with_windows_checked(!was_enabled);
            // The scheduled task is the source of truth; the copy in our registry key only makes
            // a `reg export` backup complete.
            auto s                       = settings_store_.current();
            s.startup.start_with_windows = !was_enabled;
            (void)settings_store_.update(s);
            notifier_.announce("Privacy Screen", was_enabled ? "Start with Windows disabled"
                                                             : "Start with Windows enabled");
        } else {
            core::logging::warning("Start with Windows could not be {}",
                                   was_enabled ? "disabled" : "enabled");
            notifier_.announce("Privacy Screen",
                               "Could not change the Start with Windows setting.");
        }
    };
    b.open_settings = [this]() {
        const auto before = settings_store_.current();
        auto       result = win::settings::settings_dialog::show(owner_, app_icon_, before);
        if (!result.has_value()) {
            return;
        }
        const bool persisted = settings_store_.update(*result);
        session_->update_settings(*result);
        process_detector_.set_watched(result->auto_detect.processes);
        indicator_.set_enabled(result->indicator.enabled);
        tray_.set_auto_detect_checked(result->mode == core::operation_mode::auto_remote);
        tray_.set_status_indicator_checked(result->indicator.enabled);

        tear_down_if_orphaned_after_mode_switch(before.mode, result->mode);
        if (!persisted) {
            core::logging::warning("Settings could not be saved to the registry");
        }

        if (session_->current_state() == core::session_state::active) {
            if (result->indicator.enabled) {
                indicator_.show(core::session_state::active);
            } else {
                indicator_.hide();
            }
        }
        notifier_.announce("Privacy Screen", persisted
                                                 ? "Settings updated"
                                                 : "Settings applied in memory, but could not be "
                                                   "saved to the registry.");
    };
    b.show_about = [this]() {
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
    };
    b.quit = [this]() {
        PostMessageW(owner_, WM_CLOSE, 0, 0);
    };

    if (!tray_.install(b)) {
        return false;
    }

    const auto& settings = settings_store_.current();
    tray_.set_auto_detect_checked(settings.mode == core::operation_mode::auto_remote);
    tray_.set_status_indicator_checked(indicator_.is_enabled());
    tray_.set_start_with_windows_checked(win::startup::autostart::is_enabled());

    const auto toggle_result = hotkeys_.register_hotkey(
        win::hotkey::hotkey_service::toggle_id, MOD_CONTROL | MOD_ALT, 'B', [this]() {
            const auto state = session_->current_state();
            if (state == core::session_state::active || state == core::session_state::arming) {
                session_->request_deactivate(core::trigger::hotkey,
                                             core::blackout_session::clock::now());
            } else {
                session_->request_activate(core::trigger::hotkey,
                                           core::blackout_session::clock::now());
            }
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
    session_->tick(core::blackout_session::clock::now());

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
    session_->panic();
    hotkeys_.unregister_hotkey(win::hotkey::hotkey_service::toggle_id);
    tray_.remove();
}

void composition_root::tear_down_if_orphaned_after_mode_switch(
    core::operation_mode before, core::operation_mode after) noexcept {
    if (before == after) {
        return;
    }
    const auto state = session_->current_state();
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
        session_->request_deactivate(core::trigger::tray_menu,
                                     core::blackout_session::clock::now());
    }
}

} // namespace privacy_screen::app
