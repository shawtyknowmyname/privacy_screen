// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/policy/blackout_policy.hpp"

#include <utility>

namespace privacy_screen::core {

using det_state = win::remote::remote_session_detector::state;
using mode      = infra::config::operation_mode;

blackout_policy::blackout_policy(infra::config::settings initial)
    : settings_(std::move(initial)) {}

void blackout_policy::update_settings(const infra::config::settings& updated) noexcept {
    settings_ = updated;

    // Restart the debounce window; `last_detector_state_` intentionally
    // persists because it reflects the detector, not our configuration.
    emitted_for_current_change_ = false;
    last_detector_change_       = clock::now();
    we_activated_               = false;
    saw_active_since_emit_      = false;
    always_on_emitted_          = false;
}

std::optional<session_event>
blackout_policy::evaluate(session_state current,
                          det_state     ds,
                          time_point    now) noexcept {
    // Detector flip restarts debounce; ownership (`we_activated_`) outlives
    // flips and is only released when the blackout cycle ends.
    if (ds != last_detector_state_) {
        last_detector_state_         = ds;
        last_detector_change_        = now;
        emitted_for_current_change_  = false;
        return std::nullopt;
    }

    if (current == session_state::active) {
        saw_active_since_emit_ = true;
    }

    // Release ownership on idle only when the detector no longer sees a
    // remote session, or when we never reached `active` (arming cancelled).
    if (current == session_state::idle
     && (ds != det_state::remote_active || !saw_active_since_emit_)) {
        we_activated_          = false;
        saw_active_since_emit_ = false;
    }

    switch (settings_.mode) {
        case mode::manual:
            return std::nullopt;

        case mode::always_on:
            if (current == session_state::idle && !always_on_emitted_) {
                always_on_emitted_ = true;
                return session_event{session_event_kind::activate_requested,
                                     trigger::config};
            }
            return std::nullopt;

        case mode::auto_remote: {
            if (emitted_for_current_change_) {
                return std::nullopt;
            }
            const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                        now - last_detector_change_)
                                        .count();

            if (ds == det_state::remote_active && current == session_state::idle) {
                if (elapsed_ms
                    >= static_cast<decltype(elapsed_ms)>(settings_.auto_detect.activate_delay_ms)) {
                    emitted_for_current_change_ = true;
                    we_activated_               = true;
                    return session_event{session_event_kind::activate_requested,
                                         trigger::auto_remote};
                }
            } else if (ds == det_state::no_remote
                       && current == session_state::active
                       && we_activated_) {
                // Only tear down an active state we raised ourselves.
                if (elapsed_ms
                    >= static_cast<decltype(elapsed_ms)>(settings_.auto_detect.deactivate_delay_ms)) {
                    emitted_for_current_change_ = true;
                    we_activated_               = false;
                    return session_event{session_event_kind::deactivate_requested,
                                         trigger::auto_remote};
                }
            }
            return std::nullopt;
        }
    }
    return std::nullopt;
}

} // namespace privacy_screen::core
