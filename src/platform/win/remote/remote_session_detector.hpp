// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/detection_state.hpp"

#include <string_view>

namespace privacy_screen::win::remote {

/// Detects whether a remote-access session is currently attached to this
/// Windows session.
///
/// One detector per supported remote-access app plus a generic
/// process-watchlist detector, all combined through composite_detector.
/// Each keys off an app-specific signal (window class, process
/// topology, process name) so idle tray helpers do not trigger.
/// Detectors are polled, not event-driven, so poll() must be cheap
/// and allocation-free on the hot path.
class remote_session_detector {
public:
    using state = core::detection_state;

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

} // namespace privacy_screen::win::remote
