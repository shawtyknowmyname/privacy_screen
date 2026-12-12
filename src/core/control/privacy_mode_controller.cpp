// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/control/privacy_mode_controller.hpp"

#include "core/logging/log.hpp"

#include <string_view>
#include <utility>

namespace privacy_screen::core {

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

void privacy_mode_controller::request_deactivate(trigger source, time_point now) noexcept {
    session_.request_deactivate(source, now);
    sync();
}

void privacy_mode_controller::update_settings(const settings& updated) noexcept {
    session_.update_settings(updated);
}

void privacy_mode_controller::panic() noexcept {
    session_.reset();
    blank_pending_ = false;
    if (deps_.screen != nullptr && !deps_.screen->restore_local()) {
        logging::error("Restoring the display failed");
    }
    // A blank this panic interrupted can still finish after the restore above, so an outer `sync`
    // has to treat the display as possibly blanked and restore it once more.
    blank_applied_ = syncing_;
    sync_stale_    = true;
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
    const bool wanted = session_.wants_blank();
    if (wanted != blank_applied_) {
        // Updated before the call, so that a `sync` entered from inside it does not repeat it.
        blank_applied_ = wanted;
        if (wanted) {
            blank_pending_ = !deps_.screen->blank_local();
            if (blank_pending_) {
                logging::error("Blanking the display failed; retrying on every tick");
            }
        } else {
            blank_pending_ = false;
            if (!deps_.screen->restore_local()) {
                logging::error("Restoring the display failed");
            }
        }
        return;
    }

    if (blank_pending_ && deps_.screen->is_blanked()) {
        blank_pending_ = false;
        logging::info("Display blanked after retrying");
        if (deps_.notifier != nullptr) {
            deps_.notifier->announce_state(session_state::active,
                                           describe_cause(session_.snapshot()));
        }
    }
}

void privacy_mode_controller::sync_presentation() noexcept {
    const auto& snapshot = session_.snapshot();
    if (snapshot.state == presented_state_) {
        return;
    }
    presented_state_ = snapshot.state;

    const auto reason = describe_cause(snapshot);
    if (deps_.tray != nullptr) {
        deps_.tray->set_state(snapshot.state, reason);
    }
    if (deps_.notifier != nullptr) {
        if (snapshot.state == session_state::active && blank_pending_) {
            deps_.notifier->announce_blank_failed();
        } else {
            deps_.notifier->announce_state(snapshot.state, reason);
        }
    }
    if (deps_.indicator != nullptr) {
        if (snapshot.state == session_state::active) {
            deps_.indicator->show(snapshot.state);
        } else {
            deps_.indicator->hide();
        }
    }
}

} // namespace privacy_screen::core
