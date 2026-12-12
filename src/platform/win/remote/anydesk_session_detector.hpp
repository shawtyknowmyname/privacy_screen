// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/remote_session_detector.hpp"

#include <chrono>
#include <optional>
#include <string>

namespace privacy_screen::win::remote {

/// Detects an active incoming AnyDesk session on the controlled
/// side.
///
/// Signal: a top-level window with a class name prefix of
/// `ad_watermark` (the branded watermark AnyDesk paints during a
/// live session). The window appears only after the user clicks
/// Accept, so the overlay does not raise while the Accept / Reject
/// dialog is still on screen. The class-name predicate lives in
/// `detail/anydesk_class_match.hpp` and is unit-tested
/// independently.
///
/// Scope: user-mode install, incoming session only. Outgoing
/// sessions (we are the viewer) are not detected.
///
/// Thread model: single-thread. `poll()` and `last_evidence()` must
/// be called from the same thread; `last_evidence_` is not
/// synchronised.
class anydesk_session_detector final : public core::ports::remote_session_detector {
public:
    using clock = std::chrono::steady_clock;

    explicit anydesk_session_detector(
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
