// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/dwm_process.hpp"

#include <wtsapi32.h>

#include <wchar.h>

#pragma comment(lib, "wtsapi32.lib")

namespace privacy_screen::win::display {

DWORD current_session_dwm_pid() noexcept {
    DWORD session = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &session) == 0) {
        return 0;
    }

    // ProcessIdToSessionId on dwm.exe itself is denied even to an elevated
    // caller; the terminal services enumeration filters by session without
    // opening any process.
    DWORD              level     = 0;
    WTS_PROCESS_INFOW* processes = nullptr;
    DWORD              count     = 0;
    if (WTSEnumerateProcessesExW(WTS_CURRENT_SERVER_HANDLE, &level, session,
                                 reinterpret_cast<LPWSTR*>(&processes),
                                 &count) == 0) {
        return 0;
    }

    DWORD pid = 0;
    for (DWORD i = 0; i < count; ++i) {
        const wchar_t* name = processes[i].pProcessName;
        if (name != nullptr && _wcsicmp(name, L"dwm.exe") == 0) {
            pid = processes[i].ProcessId;
            break;
        }
    }

    WTSFreeMemoryExW(WTSTypeProcessInfoLevel0, processes, count);
    return pid;
}

} // namespace privacy_screen::win::display
