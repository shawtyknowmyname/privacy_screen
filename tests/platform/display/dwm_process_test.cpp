// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/dwm_process.hpp"

#include <gtest/gtest.h>

#include <windows.h>

#include <tlhelp32.h>

#include <string>

#include <wchar.h>

namespace ps_display = privacy_screen::win::display;

namespace {

std::wstring process_name(DWORD pid) {
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return {};
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    std::wstring name;
    for (BOOL ok = Process32FirstW(snap, &entry); ok != 0;
         ok = Process32NextW(snap, &entry)) {
        if (entry.th32ProcessID == pid) {
            name = entry.szExeFile;
            break;
        }
    }
    CloseHandle(snap);
    return name;
}

} // namespace

// The overlay re-arms capture exclusion when this PID changes, so a lookup
// that always returns 0 silently disables recovery from a DWM restart.
TEST(dwm_process, finds_dwm_of_the_current_session) {
    DWORD session = 0;
    ASSERT_NE(ProcessIdToSessionId(GetCurrentProcessId(), &session), 0);
    if (session == 0) {
        GTEST_SKIP() << "session 0 has no DWM";
    }

    const DWORD pid = ps_display::current_session_dwm_pid();
    ASSERT_NE(pid, 0U);
    EXPECT_EQ(_wcsicmp(process_name(pid).c_str(), L"dwm.exe"), 0);
}
