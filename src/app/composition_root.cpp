// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "app/composition_root.hpp"

#include "core/domain/system_event.hpp"
#include "core/domain/trigger.hpp"
#include "core/logging/log.hpp"
#include "core/presentation/presenter.hpp"
#include "platform/win/common/hresult.hpp"
#include "platform/win/common/unicode.hpp"
#include "platform/win/display/wmi_backlight.hpp"
#include "platform/win/startup/task_scheduler.hpp"
#include "platform/win/system/system_info.hpp"
#include "product_info.h"

#include <chrono>
#include <format>
#include <memory>
#include <string>
#include <string_view>

namespace privacy_screen::app {

namespace {

constexpr std::uint32_t toggle_modifiers = MOD_CONTROL | MOD_ALT;
constexpr std::uint32_t toggle_key       = 'B';

// Windows sends no message when another app releases a hotkey, so a taken one is tried again at
// this pace.
constexpr auto hotkey_retry_interval = std::chrono::seconds(30);

// How long the window thread waits for the backlight to come back up before Windows goes to sleep
// or ends the session. Windows allows a few seconds before it moves on regardless.
constexpr auto suspend_wait  = std::chrono::milliseconds(1500);
constexpr auto shutdown_wait = std::chrono::seconds(2);

std::string toggle_chord() {
    return win::hotkey::describe_chord(toggle_modifiers, toggle_key);
}

} // namespace

composition_root::composition_root(HWND owner, HICON app_icon, win::background_worker& worker)
    : owner_(owner),
      worker_(worker),
      autostart_(worker, std::make_unique<win::startup::task_scheduler>(),
                 win::system::executable_path()),
      backlight_(worker, std::make_unique<win::display::wmi_backlight>()),
      screen_(&backlight_, &overlay_),
      tray_(owner, app_icon),
      notifier_(&tray_),
      indicator_([this] { return overlay_.window(); }),
      hotkeys_(owner),
      settings_({.store = settings_store_, .autostart = autostart_, .notifier = notifier_},
                [this](const core::settings& updated) noexcept {
                    privacy_.update_settings(updated, clock::now());
                }),
      privacy_({.screen    = &screen_,
                .probe     = &probe_,
                .notifier  = &notifier_,
                .tray      = &tray_,
                .indicator = &indicator_},
               settings_.current()),
      settings_dialog_(owner, win::utf8_to_wide(toggle_chord()),
                       [this](const core::settings& shown, const core::settings& edited) noexcept {
                           settings_.apply_from_dialog(shown, edited);
                       }) {}

void composition_root::bootstrap() {
    // Queued first, so it runs before privacy mode can dim the backlight again.
    backlight_.recover_from_unclean_exit();

    // Queued before the query, so that the answer counts a task this start moved or took over.
    autostart_.update_task();
    settings_.refresh_start_with_windows();

    // A failure only delays the icon, which matters when the app starts at sign-in before the
    // taskbar is up.
    tray_.install([this](core::tray_command command) { on_tray_command(command); });

    // A notification rather than a message box, which would hold up startup until dismissed.
    if (const auto registered = register_toggle_hotkey(); !registered) {
        core::logging::warning("Hotkey {} could not be registered ({}); retrying every {}",
                               toggle_chord(), win::hresult_text{registered.error()},
                               hotkey_retry_interval);
        notifier_.show(core::presentation::hotkey_unavailable(toggle_chord()));
        next_hotkey_attempt_ = clock::now() + hotkey_retry_interval;
    }

    booted_ = true;
}

void composition_root::on_tick() noexcept {
    if (!booted_) {
        return;
    }
    const auto now = clock::now();
    privacy_.tick(now);
    retry_tray(now);
    retry_hotkey(now);
}

void composition_root::retry_tray(clock::time_point now) noexcept {
    // Explorer answers `Shell_NotifyIcon` with a timeout while it is busy, for example during
    // sign-in, and sends no broadcast once it is ready.
    constexpr auto interval = std::chrono::seconds(5);
    if (tray_.is_installed() || now < next_tray_attempt_) {
        return;
    }
    next_tray_attempt_ = now + interval;
    if (tray_.reinstall()) {
        core::logging::info("Tray icon added after retrying");
    }
}

void composition_root::retry_hotkey(clock::time_point now) noexcept {
    if (hotkeys_.is_registered(win::hotkey::hotkey_service::toggle_id)
        || now < next_hotkey_attempt_) {
        return;
    }
    next_hotkey_attempt_ = now + hotkey_retry_interval;
    if (register_toggle_hotkey()) {
        core::logging::info("Hotkey {} registered after retrying", toggle_chord());
        notifier_.show(core::presentation::hotkey_available(toggle_chord()));
    }
}

std::expected<void, HRESULT> composition_root::register_toggle_hotkey() {
    return hotkeys_.register_hotkey(
        win::hotkey::hotkey_service::toggle_id, toggle_modifiers, toggle_key,
        [this] { privacy_.toggle(core::trigger::hotkey, clock::now()); });
}

bool composition_root::translate_dialog_message(MSG& message) noexcept {
    return settings_dialog_.translate(message);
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
    if (!tray_.reinstall()) {
        core::logging::error("Tray icon could not be added back after Explorer restarted");
    }
}

void composition_root::on_worker_results() noexcept {
    // A result that arrives once shutdown has begun would drive a session that is being torn down.
    if (booted_) {
        worker_.run_completions();
    }
}

void composition_root::on_system_event(core::system_event event) noexcept {
    core::logging::info("System event: {}", core::to_string(event));
    if (event == core::system_event::session_ending) {
        // Windows may terminate the process as soon as the message is answered, without a
        // `WM_DESTROY`, and a dimmed backlight would outlive the session. Restart Manager sends the
        // same message when it closes the app for an update and expects it to exit.
        on_shutdown();
        PostMessageW(owner_, WM_CLOSE, 0, 0);
        return;
    }
    if (!booted_) {
        return;
    }
    privacy_.on_system_event(event);
    if (event == core::system_event::suspending && !worker_.wait_idle(suspend_wait)) {
        core::logging::warning("The backlight may still be dimmed as the computer goes to sleep");
    }
}

void composition_root::on_shutdown() noexcept {
    if (!booted_) {
        return;
    }
    // Cleared first because `Shell_NotifyIcon` waits on Explorer and lets sent messages such as
    // `WM_POWERBROADCAST` in, and an event handled during teardown must not drive the session.
    booted_ = false;

    settings_dialog_.close();
    privacy_.stop(clock::now());
    // Windows may end the process as soon as this returns, and a dimmed backlight would outlive it.
    if (!worker_.wait_idle(shutdown_wait)) {
        core::logging::warning("The backlight may still be dimmed at exit");
    }
    hotkeys_.unregister_hotkey(win::hotkey::hotkey_service::toggle_id);
    tray_.remove();
}

void composition_root::on_tray_command(core::tray_command command) noexcept {
    switch (command) {
        case core::tray_command::toggle_privacy_mode:
            privacy_.toggle(core::trigger::tray_menu, clock::now());
            return;
        case core::tray_command::toggle_auto_detect:
            settings_.toggle_auto_detect();
            return;
        case core::tray_command::toggle_status_badge:
            settings_.toggle_status_badge();
            return;
        case core::tray_command::toggle_start_with_windows:
            settings_.toggle_start_with_windows();
            return;
        case core::tray_command::open_settings:
            settings_dialog_.open(settings_.current());
            return;
        case core::tray_command::show_about:
            show_about();
            return;
        case core::tray_command::quit:
            PostMessageW(owner_, WM_CLOSE, 0, 0);
            return;
    }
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

} // namespace privacy_screen::app
