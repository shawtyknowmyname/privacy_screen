// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/detection_state.hpp"

#include <string_view>

namespace privacy_screen::core::ports {

/// Tells whether a remote-access session is attached to the user's session.
///
/// Polled on every tick rather than notified, so `poll()` must be cheap and
/// must not allocate on the hot path.
class remote_session_detector {
public:
    using state = detection_state;

    remote_session_detector()                                          = default;
    remote_session_detector(const remote_session_detector&)            = delete;
    remote_session_detector(remote_session_detector&&)                 = delete;
    remote_session_detector& operator=(const remote_session_detector&) = delete;
    remote_session_detector& operator=(remote_session_detector&&)      = delete;
    virtual ~remote_session_detector()                                 = default;

    [[nodiscard]] virtual state poll() noexcept = 0;

    /// Short human-readable description of what the last positive poll
    /// saw, e.g. "AnyDesk session" or "RustDesk session active (3
    /// rustdesk.exe)". Empty when state is not `remote_active`. Used
    /// for log messages and the tray tooltip.
    [[nodiscard]] virtual std::string_view last_evidence() const noexcept = 0;
};

} // namespace privacy_screen::core::ports
