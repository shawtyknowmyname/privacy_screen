// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/presentation/presenter.hpp"

#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace privacy_screen::core::presentation {

namespace {

// A watched process is named by its executable, which the user put on the list themselves.
std::string session_name(const detected_session& detected) {
    switch (detected.tool) {
        case remote_tool::remote_desktop:
            return "Remote Desktop session";
        case remote_tool::anydesk:
            return "AnyDesk session";
        case remote_tool::rustdesk:
            return "RustDesk session";
        case remote_tool::teamviewer:
            return "TeamViewer session";
        case remote_tool::watched_process:
            return detected.evidence;
    }
    return {};
}

// Why privacy mode is on, in the user's terms. Empty when the user turned it on themselves.
std::string reason_of(const session_snapshot& snapshot) {
    switch (snapshot.cause) {
        // Without a detected session, privacy mode came over from always-on and auto-detect has
        // not named a session yet; there may be none.
        case trigger::auto_remote:
            return snapshot.detected.has_value() ? session_name(*snapshot.detected) : std::string{};
        case trigger::config:
            return "always on";
        case trigger::hotkey:
        case trigger::tray_menu:
        case trigger::exit:
        case trigger::timeout:
        case trigger::settings:
            return {};
    }
    return {};
}

std::string with_reason(std::string_view text, const session_snapshot& snapshot) {
    std::string out{text};
    if (const auto reason = reason_of(snapshot); !reason.empty()) {
        out += " (";
        out += reason;
        out += ')';
    }
    return out;
}

std::string tooltip_for(privacy_status status, const session_snapshot& snapshot) {
    switch (status) {
        case privacy_status::off:
            return "Privacy mode off";
        case privacy_status::turning_on:
            return with_reason("Privacy mode turning on", snapshot);
        case privacy_status::on:
            return with_reason("Privacy mode on", snapshot);
        case privacy_status::not_blanked:
            return with_reason("Screen not blanked, retrying", snapshot);
        case privacy_status::turning_off:
            return "Privacy mode turning off";
    }
    return {};
}

bool is_on_or_turning_on(privacy_status status) noexcept {
    return status == privacy_status::turning_on || status == privacy_status::on
           || status == privacy_status::not_blanked;
}

menu_item command(tray_command what, std::string label, bool checked = false) {
    return {.command = what, .label = std::move(label), .checked = checked};
}

menu_item separator() {
    return {};
}

notification turned_on(const session_snapshot& snapshot) {
    return {.title = "Privacy mode on",
            .body  = with_reason("The local display is blank", snapshot) + "."};
}

} // namespace

privacy_status status_of(session_state state, bool display_blanked) noexcept {
    switch (state) {
        case session_state::idle:
            return privacy_status::off;
        case session_state::arming:
            return privacy_status::turning_on;
        case session_state::active:
            return display_blanked ? privacy_status::on : privacy_status::not_blanked;
        case session_state::disarming:
            return privacy_status::turning_off;
    }
    return privacy_status::off;
}

tray_view tray(privacy_status status, const session_snapshot& snapshot, const settings& current) {
    const bool on = is_on_or_turning_on(status);
    return {
        .tooltip = tooltip_for(status, snapshot),
        .menu =
            {
                command(tray_command::toggle_privacy_mode,
                        on ? "&Turn privacy mode off" : "&Turn privacy mode on"),
                separator(),
                command(tray_command::toggle_auto_detect, "Auto-detect remote sessions",
                        current.mode == operation_mode::auto_remote),
                command(tray_command::toggle_status_badge, "Show status indicator",
                        current.indicator.enabled),
                command(tray_command::toggle_start_with_windows, "Start with Windows",
                        current.startup.start_with_windows),
                separator(),
                command(tray_command::open_settings, "&Settings..."),
                command(tray_command::show_about, "&About"),
                separator(),
                command(tray_command::quit, "E&xit"),
            },
    };
}

badge_view badge(privacy_status status, const settings& current) {
    return {.visible = status == privacy_status::on && current.indicator.enabled,
            .text    = "PRIVACY MODE ON"};
}

std::optional<notification> notification_for_change(privacy_status before, privacy_status after,
                                                    const session_snapshot& snapshot) {
    if (before == after) {
        return std::nullopt;
    }
    switch (after) {
        case privacy_status::on:
            return turned_on(snapshot);
        case privacy_status::not_blanked:
            return notification{.title = "Screen not blanked",
                                .body  = "The local display could not be blanked. Retrying."};
        case privacy_status::off:
            // The display is covered only once privacy mode is on, so stopping while it turns on
            // leaves nothing to tell.
            if (before == privacy_status::turning_on) {
                return std::nullopt;
            }
            return notification{.title = "Privacy mode off",
                                .body  = "The local display is visible again."};
        case privacy_status::turning_on:
        case privacy_status::turning_off:
            return std::nullopt;
    }
    return std::nullopt;
}

notification notification_for(notice what) {
    switch (what) {
        case notice::auto_detect_on:
            return {.title = "Auto-detect on",
                    .body  = "Privacy mode turns on when a remote session starts."};
        case notice::auto_detect_off:
            return {.title = "Auto-detect off",
                    .body  = "Use the hotkey or the tray menu to turn privacy mode on."};
        case notice::start_with_windows_on:
            return {.title = "Start with Windows on",
                    .body  = "Privacy Screen starts when you sign in."};
        case notice::start_with_windows_off:
            return {.title = "Start with Windows off",
                    .body  = "Privacy Screen no longer starts when you sign in."};
        case notice::start_with_windows_failed:
            return {.title = "Start with Windows not changed",
                    .body  = "The scheduled task could not be updated."};
        case notice::setting_not_saved:
            return {.title = "Setting not saved",
                    .body  = "The change applies now but could not be saved to the registry. It "
                             "reverts on the next start."};
        case notice::settings_saved:
            return {.title = "Settings saved", .body = "The new settings apply now."};
        case notice::settings_not_saved:
            return {.title = "Settings not saved",
                    .body  = "The new settings apply now but could not be saved to the registry. "
                             "They revert on the next start."};
    }
    return {};
}

notification hotkey_unavailable(std::string_view chord) {
    return {.title = "Hotkey unavailable",
            .body  = std::format("{} could not be registered, most likely because another app uses "
                                  "it. Use the tray menu until the hotkey starts working.",
                                 chord)};
}

notification hotkey_available(std::string_view chord) {
    return {.title = "Hotkey available",
            .body  = std::format("{} now turns privacy mode on and off.", chord)};
}

} // namespace privacy_screen::core::presentation
