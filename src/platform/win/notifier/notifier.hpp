// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/common/session_state.hpp"

#include <string_view>

namespace privacy_screen::win::notifier {

/// Surfaces short user-visible notifications about state transitions.
class notifier {
public:
    notifier()                           = default;
    notifier(const notifier&)            = delete;
    notifier(notifier&&)                 = delete;
    notifier& operator=(const notifier&) = delete;
    notifier& operator=(notifier&&)      = delete;
    virtual ~notifier()                  = default;

    /// Toasts a message for a state transition. `reason` is a short tag
    /// ("auto: AnyDesk.exe detected", "hotkey", "panic") shown in the subtitle.
    virtual void announce_state(core::session_state new_state,
                                std::string_view    reason) noexcept = 0;

    /// Replaces the `active` toast when entering active could not blank the
    /// display. The screen controller keeps retrying, and `announce_state`
    /// for `active` follows once the display is actually blank.
    virtual void announce_blank_failed() noexcept = 0;

    /// Freeform notification for non-state events.
    virtual void announce(std::string_view title,
                          std::string_view body) noexcept = 0;
};

} // namespace privacy_screen::win::notifier
