// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

namespace privacy_screen::win::display {

/// PID of the dwm.exe that composes the caller's session, or 0 if it cannot be
/// determined. DWM comes back with a new PID after a restart, which is how the
/// overlay notices one.
[[nodiscard]] DWORD current_session_dwm_pid() noexcept;

} // namespace privacy_screen::win::display
