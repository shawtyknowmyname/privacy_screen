// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/settings/settings_service.hpp"

#include "core/logging/log.hpp"

#include <optional>
#include <utility>

namespace privacy_screen::core {

namespace {

using presentation::notice;

template <typename T>
void take_change(T& target, const T& shown, const T& edited) {
    if (edited != shown) {
        target = edited;
    }
}

// Whether the app starts with Windows is left out: it changes through the autostart port.
settings merged(const settings& base, const settings& shown, const settings& edited) {
    settings result = base;
    take_change(result.mode, shown.mode, edited.mode);
    take_change(result.auto_detect.activate_delay_ms, shown.auto_detect.activate_delay_ms,
                edited.auto_detect.activate_delay_ms);
    take_change(result.auto_detect.deactivate_delay_ms, shown.auto_detect.deactivate_delay_ms,
                edited.auto_detect.deactivate_delay_ms);
    take_change(result.auto_detect.processes, shown.auto_detect.processes,
                edited.auto_detect.processes);
    take_change(result.transitions.arming_ms, shown.transitions.arming_ms,
                edited.transitions.arming_ms);
    take_change(result.transitions.disarming_ms, shown.transitions.disarming_ms,
                edited.transitions.disarming_ms);
    take_change(result.indicator.enabled, shown.indicator.enabled, edited.indicator.enabled);
    return result;
}

} // namespace

settings_service::settings_service(dependencies deps, change_handler on_change)
    : deps_(deps),
      on_change_(std::move(on_change)),
      current_(deps.store.load()) {}

void settings_service::refresh_start_with_windows() noexcept {
    (void)deps_.autostart.query([this](std::optional<bool> enabled) noexcept {
        if (enabled) {
            mirror_start_with_windows(*enabled);
        }
    });
}

void settings_service::toggle_auto_detect() noexcept {
    auto       updated    = current_;
    const bool turning_on = updated.mode != operation_mode::auto_remote;
    updated.mode          = turning_on ? operation_mode::auto_remote : operation_mode::manual;
    if (!commit(std::move(updated))) {
        notify(notice::setting_not_saved);
        return;
    }
    notify(turning_on ? notice::auto_detect_on : notice::auto_detect_off);
}

void settings_service::toggle_status_badge() noexcept {
    auto updated              = current_;
    updated.indicator.enabled = !updated.indicator.enabled;
    if (!commit(std::move(updated))) {
        notify(notice::setting_not_saved);
    }
}

void settings_service::toggle_start_with_windows() noexcept {
    if (autostart_requests_ > 0) {
        return;
    }
    request_start_with_windows(!current_.startup.start_with_windows, true);
}

void settings_service::apply_from_dialog(const settings& shown, const settings& edited) noexcept {
    notify(commit(merged(current_, shown, edited)) ? notice::settings_saved
                                                   : notice::settings_not_saved);
    if (edited.startup.start_with_windows != shown.startup.start_with_windows) {
        // "Settings saved" already covers it unless it fails.
        request_start_with_windows(edited.startup.start_with_windows, false);
    }
}

bool settings_service::commit(settings updated) noexcept {
    current_         = std::move(updated);
    const bool saved = deps_.store.save(current_);
    if (!saved) {
        logging::warning("Settings could not be saved");
    }
    on_change_(current_);
    return saved;
}

void settings_service::request_start_with_windows(bool enabled, bool announce) noexcept {
    ++autostart_requests_;
    const bool requested =
        deps_.autostart.set_enabled(enabled, [this, announce](std::optional<bool> result) noexcept {
            --autostart_requests_;
            if (!result) {
                notify(notice::start_with_windows_failed);
                return;
            }
            mirror_start_with_windows(*result);
            if (announce) {
                notify(*result ? notice::start_with_windows_on : notice::start_with_windows_off);
            }
        });
    if (!requested) {
        --autostart_requests_;
        notify(notice::start_with_windows_failed);
    }
}

void settings_service::mirror_start_with_windows(bool enabled) noexcept {
    if (current_.startup.start_with_windows == enabled) {
        return;
    }
    current_.startup.start_with_windows = enabled;
    on_change_(current_);
}

void settings_service::notify(notice what) noexcept {
    deps_.notifier.show(presentation::notification_for(what));
}

} // namespace privacy_screen::core
