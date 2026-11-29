// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/remote/rustdesk_session_detector.hpp"

#include "platform/win/remote/detail/rustdesk_state_decider.hpp"

#include <windows.h>
#include <tlhelp32.h>

#include <cstdio>
#include <optional>
#include <string>

namespace privacy_screen::win::remote {

namespace {

constexpr wchar_t rustdesk_exe_name[] = L"rustdesk.exe";

// Returns the number of rustdesk.exe processes in the caller's
// Windows session, or nullopt if the enumeration itself failed.
std::optional<std::size_t> count_rustdesk_in_our_session() noexcept {
    DWORD our_session = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &our_session) == 0) {
        return std::nullopt;
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    std::size_t count = 0;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snap, &entry) != 0) {
        do {
            if (_wcsicmp(entry.szExeFile, rustdesk_exe_name) != 0) {
                continue;
            }
            DWORD pid_session = 0;
            if (ProcessIdToSessionId(entry.th32ProcessID,
                                     &pid_session) == 0) {
                continue;
            }
            if (pid_session == our_session) {
                ++count;
            }
        } while (Process32NextW(snap, &entry) != 0);
    }
    CloseHandle(snap);
    return count;
}

} // namespace

rustdesk_session_detector::rustdesk_session_detector(
    std::chrono::milliseconds cache_window)
    : cache_window_(cache_window) {}

remote_session_detector::state rustdesk_session_detector::poll() noexcept {
    const auto now = clock::now();
    if (last_poll_.has_value() && (now - *last_poll_) < cache_window_) {
        return cached_;
    }
    last_poll_ = now;
    cached_    = scan_now();
    return cached_;
}

std::string_view rustdesk_session_detector::last_evidence() const noexcept {
    return last_evidence_;
}

remote_session_detector::state rustdesk_session_detector::scan_now() noexcept {
    const auto n = count_rustdesk_in_our_session();
    const auto decided = detail::decide_rustdesk_state(n);
    if (decided == state::remote_active) {
        char buf[64]{};
        std::snprintf(buf, sizeof(buf),
                      "RustDesk session active (%zu rustdesk.exe)", *n);
        last_evidence_ = buf;
    } else {
        last_evidence_.clear();
    }
    return decided;
}

} // namespace privacy_screen::win::remote
