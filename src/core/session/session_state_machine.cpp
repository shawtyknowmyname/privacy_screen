// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/session/session_state_machine.hpp"

namespace privacy_screen::core {

transition_effects session_state_machine::apply(session_event ev) noexcept {
    transition_effects fx{};

    // Stopping bypasses the transition graph from any state.
    if (ev.kind == session_event_kind::stop) {
        current_ = session_state::idle;
        return fx;
    }

    switch (current_) {
        case session_state::idle:
            if (ev.kind == session_event_kind::activate_requested) {
                current_              = session_state::arming;
                fx.start_arming_timer = true;
            }
            break;

        case session_state::arming:
            if (ev.kind == session_event_kind::arming_elapsed) {
                current_ = session_state::active;
            } else if (ev.kind == session_event_kind::deactivate_requested) {
                // Cancelled before the display was blanked.
                current_ = session_state::idle;
            }
            break;

        case session_state::active:
            if (ev.kind == session_event_kind::deactivate_requested) {
                current_                 = session_state::disarming;
                fx.start_disarming_timer = true;
            }
            break;

        case session_state::disarming:
            if (ev.kind == session_event_kind::disarming_elapsed) {
                current_ = session_state::idle;
            } else if (ev.kind == session_event_kind::activate_requested) {
                // The user changed their mind inside the disarm window; the display is restored
                // already, so going back skips arming.
                current_ = session_state::active;
            }
            break;
    }

    return fx;
}

} // namespace privacy_screen::core
