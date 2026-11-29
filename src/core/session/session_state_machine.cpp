// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/session/session_state_machine.hpp"

namespace privacy_screen::core {

transition_effects session_state_machine::apply(session_event ev) noexcept {
    transition_effects fx{};

    // Panic bypasses the transition graph from any state: restore and idle.
    if (ev.kind == session_event_kind::panic) {
        current_         = session_state::idle;
        fx.enter_restore = true;
        fx.notify        = true;
        return fx;
    }

    switch (current_) {
        case session_state::idle:
            if (ev.kind == session_event_kind::activate_requested) {
                current_              = session_state::arming;
                fx.start_arming_timer = true;
                fx.notify             = true;
            }
            break;

        case session_state::arming:
            if (ev.kind == session_event_kind::arming_elapsed) {
                current_       = session_state::active;
                fx.enter_blank = true;
                fx.notify      = true;
            } else if (ev.kind == session_event_kind::deactivate_requested) {
                // Cancel before the display blanked; no restore needed.
                current_  = session_state::idle;
                fx.notify = true;
            }
            break;

        case session_state::active:
            if (ev.kind == session_event_kind::deactivate_requested) {
                current_                 = session_state::disarming;
                fx.enter_restore         = true;
                fx.start_disarming_timer = true;
                fx.notify                = true;
            }
            break;

        case session_state::disarming:
            if (ev.kind == session_event_kind::disarming_elapsed) {
                current_  = session_state::idle;
                fx.notify = true;
            } else if (ev.kind == session_event_kind::activate_requested) {
                // Re-activate inside the disarm window: overlay was torn
                // down, so re-blank immediately and skip arming.
                current_       = session_state::active;
                fx.enter_blank = true;
                fx.notify      = true;
            }
            break;
    }

    return fx;
}

} // namespace privacy_screen::core
