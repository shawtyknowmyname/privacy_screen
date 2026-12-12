// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/remote_session_detector.hpp"

#include <chrono>
#include <optional>
#include <string>

namespace privacy_screen::win::remote {

/// Detects an active incoming RustDesk session on the controlled
/// side.
///
/// Signal: the count of `rustdesk.exe` processes in the caller's
/// Windows session. An active incoming session adds a stream-worker
/// process beyond the main + `--cm` baseline, so the count crosses
/// a threshold that the Accept/Reject prompt alone does not reach.
/// The decision function lives in
/// `detail/rustdesk_state_decider.hpp` and is unit-tested
/// independently.
///
/// Scope: user-mode install, incoming session only. Service-mode
/// installs and outgoing sessions are known false-positive surfaces.
///
/// Thread model: single-thread. `poll()` and `last_evidence()` must
/// be called from the same thread; `last_evidence_` is not
/// synchronised.
class rustdesk_session_detector final : public core::ports::remote_session_detector {
public:
    using clock = std::chrono::steady_clock;

    explicit rustdesk_session_detector(
        std::chrono::milliseconds cache_window = std::chrono::milliseconds{1000});

    [[nodiscard]] state            poll() noexcept override;
    [[nodiscard]] std::string_view last_evidence() const noexcept override;

private:
    [[nodiscard]] state scan_now() noexcept;

    std::chrono::milliseconds        cache_window_;
    std::optional<clock::time_point> last_poll_{};
    state                            cached_ = state::unknown;
    std::string                      last_evidence_;
};

} // namespace privacy_screen::win::remote
