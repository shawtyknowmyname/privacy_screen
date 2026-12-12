// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>
#include <string_view>

namespace privacy_screen::core {

/// Lifecycle states of a blackout session. `arming`/`disarming` are
/// short-lived transition states; a stop routes straight to `idle`.
enum class session_state : std::uint8_t {
    idle      = 0,
    arming    = 1,
    active    = 2,
    disarming = 3,
};

[[nodiscard]] constexpr std::string_view to_string(session_state s) noexcept {
    switch (s) {
        case session_state::idle:
            return "idle";
        case session_state::arming:
            return "arming";
        case session_state::active:
            return "active";
        case session_state::disarming:
            return "disarming";
    }
    return "unknown";
}

} // namespace privacy_screen::core
