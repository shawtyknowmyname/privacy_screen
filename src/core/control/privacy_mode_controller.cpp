// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/control/privacy_mode_controller.hpp"

#include "core/logging/log.hpp"

#include <string_view>
#include <utility>

namespace privacy_screen::core {

namespace {

// The remote side sees the overlay as a black screen.
bool exposed_to_capture(const display_report& report) noexcept {
    return report.covered && !report.capture_excluded;
}

} // namespace

privacy_mode_controller::privacy_mode_controller(dependencies deps, settings initial)
    : deps_(deps),
      session_(std::move(initial)) {}

void privacy_mode_controller::tick(time_point now) noexcept {
    auto             detection = detection_state::unknown;
    std::string_view evidence;
    if (deps_.detector != nullptr) {
        detection = deps_.detector->poll();
        evidence  = deps_.detector->last_evidence();
    }
    session_.tick(now, detection, evidence);
    sync();
}

void privacy_mode_controller::toggle(trigger source, time_point now) noexcept {
    session_.toggle(source, now);
    sync();
}

void privacy_mode_controller::on_system_event(system_event event) noexcept {
    switch (event) {
        case system_event::suspending:
            suspended_ = true;
            break;
        case system_event::resumed:
        case system_event::session_unlocked:
            suspended_ = false;
            if (deps_.screen != nullptr) {
                deps_.screen->invalidate();
            }
            break;
        case system_event::display_changed:
            // Resizes the overlay and moves the badge now rather than on the next tick.
            break;
        case system_event::session_locked:
        case system_event::console_connected:
        case system_event::console_disconnected:
        case system_event::remote_connected:
        case system_event::remote_disconnected:
        case system_event::session_ending:
            return;
    }
    sync();
}

void privacy_mode_controller::update_settings(const settings& updated, time_point now) noexcept {
    session_.update_settings(updated, now);
    sync();
}

void privacy_mode_controller::panic() noexcept {
    session_.reset();
    if (deps_.screen != nullptr) {
        display_ = deps_.screen->reconcile({});
    }
    // An interrupted sync further up the stack must not finish with the state it read before.
    sync_stale_ = true;
}

void privacy_mode_controller::sync() noexcept {
    if (syncing_) {
        sync_stale_ = true;
        return;
    }
    syncing_ = true;
    do {
        sync_stale_ = false;
        sync_display();
        sync_presentation();
    } while (sync_stale_);
    syncing_ = false;
}

void privacy_mode_controller::sync_display() noexcept {
    if (deps_.screen == nullptr) {
        return;
    }
    const bool blank  = session_.wants_blank();
    const auto report = deps_.screen->reconcile({.covered = blank, .dimmed = blank && !suspended_});
    if (exposed_to_capture(report) && !exposed_to_capture(display_)) {
        logging::warning("The overlay could not be excluded from capture, so the remote side sees "
                         "a black screen");
    }
    display_ = report;
}

void privacy_mode_controller::sync_presentation() noexcept {
    const auto& snapshot = session_.snapshot();
    const auto& current  = session_.current_settings();
    const auto  status   = presentation::status_of(snapshot.state, display_.covered);

    if (status != presented_status_) {
        on_status_changed(std::exchange(presented_status_, status), status);
    }
    if (deps_.indicator != nullptr) {
        deps_.indicator->reconcile(presentation::badge(status, current));
    }
    if (deps_.tray != nullptr) {
        auto view = presentation::tray(status, snapshot, current);
        if (view != rendered_tray_) {
            deps_.tray->render(view);
            rendered_tray_ = std::move(view);
        }
    }
}

void privacy_mode_controller::on_status_changed(presentation::privacy_status before,
                                                presentation::privacy_status after) noexcept {
    using presentation::privacy_status;
    // Logged once per change rather than per retry, since the log is read after the fact to
    // explain why the screen stayed visible.
    if (after == privacy_status::not_blanked) {
        logging::error("Blanking the display failed; retrying on every tick");
    } else if (before == privacy_status::not_blanked && after == privacy_status::on) {
        logging::info("Display blanked after retrying");
    }

    if (deps_.notifier != nullptr) {
        if (const auto message =
                presentation::notification_for_change(before, after, session_.snapshot())) {
            deps_.notifier->show(*message);
        }
    }
}

} // namespace privacy_screen::core
