// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/remote/rdp_session_detector.hpp"

#include <windows.h>

namespace privacy_screen::win::remote {

remote_session_detector::state rdp_session_detector::poll() noexcept {
    if (GetSystemMetrics(SM_REMOTESESSION) != 0) {
        last_evidence_ = "RDP session";
        return state::remote_active;
    }
    last_evidence_.clear();
    return state::no_remote;
}

std::string_view rdp_session_detector::last_evidence() const noexcept {
    return last_evidence_;
}

} // namespace privacy_screen::win::remote
