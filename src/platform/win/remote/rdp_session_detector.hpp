// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/remote_session_detector.hpp"

#include <string>

namespace privacy_screen::win::remote {

/// Detects a native Windows Remote Desktop (mstsc / RDP) session
/// attached to the caller's session.
///
/// Signal: `GetSystemMetrics(SM_REMOTESESSION)`, the kernel's own
/// "this user is logged in over RDP" flag. Unambiguous, no process
/// topology guessing. Returns true for mstsc, Remote Assistance,
/// Shadow Connect and any other Terminal Services client.
class rdp_session_detector final : public core::ports::remote_session_detector {
public:
    [[nodiscard]] state            poll() noexcept override;
    [[nodiscard]] std::string_view last_evidence() const noexcept override;

private:
    std::string last_evidence_;
};

} // namespace privacy_screen::win::remote
