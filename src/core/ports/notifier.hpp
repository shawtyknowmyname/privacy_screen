// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/session_state.hpp"

#include <string_view>

namespace privacy_screen::core::ports {

/// Shows short notifications to the local user.
class notifier {
public:
    notifier()                           = default;
    notifier(const notifier&)            = delete;
    notifier(notifier&&)                 = delete;
    notifier& operator=(const notifier&) = delete;
    notifier& operator=(notifier&&)      = delete;
    virtual ~notifier()                  = default;

    /// Announces a state transition. `reason` is a short tag such as
    /// "hotkey" or "auto: AnyDesk session".
    virtual void announce_state(session_state new_state, std::string_view reason) noexcept = 0;

    /// Announced instead of `active` when entering it could not blank the
    /// display. The screen controller keeps retrying, and `announce_state`
    /// for `active` follows once the display really is blank.
    virtual void announce_blank_failed() noexcept = 0;

    /// Freeform notification for non-state events.
    virtual void announce(std::string_view title, std::string_view body) noexcept = 0;
};

} // namespace privacy_screen::core::ports
