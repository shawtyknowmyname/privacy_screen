// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/dwm_process.hpp"

#include "platform/win/system/session_processes.hpp"

#include <wchar.h>

namespace privacy_screen::win::display {

DWORD current_session_dwm_pid() noexcept {
    const auto processes = system::enumerate_session_processes();
    if (!processes.has_value()) {
        return 0;
    }
    for (const auto& process : processes->entries()) {
        if (process.pProcessName != nullptr && _wcsicmp(process.pProcessName, L"dwm.exe") == 0) {
            return process.ProcessId;
        }
    }
    return 0;
}

} // namespace privacy_screen::win::display
