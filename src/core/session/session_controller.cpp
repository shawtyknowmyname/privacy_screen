// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/session/session_controller.hpp"

#include "core/logging/log.hpp"

#include <chrono>
#include <format>
#include <utility>

namespace privacy_screen::core {

std::string describe_cause(const session_snapshot& snapshot) {
    switch (snapshot.cause) {
        case trigger::hotkey:
            return "hotkey";
        case trigger::tray_menu:
            return "tray menu";
        case trigger::panic:
            return "panic";
        case trigger::timeout:
            return "timeout";
        case trigger::config:
            return "config: always-on";
        case trigger::settings:
            return "settings change";
        case trigger::auto_remote:
            if (!snapshot.detected.has_value()) {
                return "auto";
            }
            if (snapshot.detected->evidence.empty()) {
                return std::format("auto: {}", to_string(snapshot.detected->tool));
            }
            return std::format("auto: {} ({})", to_string(snapshot.detected->tool),
                               snapshot.detected->evidence);
    }
    return {};
}

session_controller::session_controller(settings initial)
    : settings_(std::move(initial)),
      policy_(settings_) {}

void session_controller::update_settings(const settings& updated, time_point now) noexcept {
    const bool mode_changed = updated.mode != settings_.mode;
    settings_               = updated;
    policy_.update_settings(settings_, now);
    if (mode_changed) {
        end_orphaned_activation(now);
    }
}

void session_controller::end_orphaned_activation(time_point now) noexcept {
    const auto state = snapshot_.state;
    if (state != session_state::arming && state != session_state::active) {
        return;
    }
    const bool raised_by_policy =
        snapshot_.cause == trigger::auto_remote || snapshot_.cause == trigger::config;
    if (raised_by_policy && settings_.mode != operation_mode::always_on) {
        request_deactivate(trigger::settings, now);
    }
}

void session_controller::request_activate(trigger source, time_point now) noexcept {
    apply({session_event_kind::activate_requested, source}, now);
}

void session_controller::request_deactivate(trigger source, time_point now) noexcept {
    apply({session_event_kind::deactivate_requested, source}, now);
}

void session_controller::toggle(trigger source, time_point now) noexcept {
    const auto state = snapshot_.state;
    if (state == session_state::active || state == session_state::arming) {
        request_deactivate(source, now);
    } else {
        request_activate(source, now);
    }
}

void session_controller::reset() noexcept {
    if (snapshot_.state != session_state::idle) {
        logging::info("State {} -> idle (panic)", to_string(snapshot_.state));
    }
    machine_.reset_to_idle();
    snapshot_.state = session_state::idle;
    arming_expiry_.reset();
    disarming_expiry_.reset();
}

void session_controller::tick(time_point now, const detection& detected) noexcept {
    if (arming_expiry_.has_value() && now >= *arming_expiry_) {
        arming_expiry_.reset();
        apply({session_event_kind::arming_elapsed, trigger::timeout}, now);
    }
    if (disarming_expiry_.has_value() && now >= *disarming_expiry_) {
        disarming_expiry_.reset();
        apply({session_event_kind::disarming_elapsed, trigger::timeout}, now);
    }

    // The policy debounces, so evaluating it every tick yields at most one event per stable state.
    if (const auto event = policy_.evaluate(machine_.current(), detected.state, now)) {
        apply(*event, now, detected.session);
    }
}

void session_controller::apply(session_event event, time_point now,
                               const std::optional<detected_session>& detected) noexcept {
    const auto before  = machine_.current();
    const auto effects = machine_.apply(event);
    const auto after   = machine_.current();

    if (after != before) {
        snapshot_.state = after;
        // A timer event keeps the cause of the request that started the transition, so the
        // tooltip does not change in the middle of it.
        if (event.source != trigger::timeout) {
            snapshot_.cause    = event.source;
            snapshot_.detected = detected;
        }
        logging::info("State {} -> {} ({})", to_string(before), to_string(after),
                      describe_cause(snapshot_));
    }

    if (after != session_state::arming) {
        arming_expiry_.reset();
    }
    if (after != session_state::disarming) {
        disarming_expiry_.reset();
    }
    if (effects.start_arming_timer) {
        arming_expiry_ = now + std::chrono::milliseconds(settings_.transitions.arming_ms);
    }
    if (effects.start_disarming_timer) {
        disarming_expiry_ = now + std::chrono::milliseconds(settings_.transitions.disarming_ms);
    }
}

} // namespace privacy_screen::core
