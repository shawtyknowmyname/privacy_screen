// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/remote/teamviewer_session_detector.hpp"

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace privacy_screen::win::remote {

namespace {

constexpr wchar_t teamviewer_main_exe[]    = L"teamviewer.exe";
constexpr wchar_t teamviewer_desktop_exe[] = L"teamviewer_desktop.exe";
// `wcscmp` (not `_wcsicmp`): Windows registers window classes
// case-sensitively, so matching the exact casing locks out plug-in
// classes that happen to share the lowercased spelling.
constexpr wchar_t teamviewer_panel_class[] = L"TV_ControlWin";

std::optional<std::unordered_set<DWORD>>
collect_teamviewer_pids_in_our_session() noexcept {
    DWORD our_session = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &our_session) == 0) {
        return std::nullopt;
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    std::unordered_set<DWORD> pids;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snap, &entry) == 0) {
        const DWORD err = GetLastError();
        CloseHandle(snap);
        if (err == ERROR_NO_MORE_FILES) {
            return pids;
        }
        return std::nullopt;
    }
    do {
        const bool is_tv =
            _wcsicmp(entry.szExeFile, teamviewer_main_exe)    == 0 ||
            _wcsicmp(entry.szExeFile, teamviewer_desktop_exe) == 0;
        if (!is_tv) {
            continue;
        }
        DWORD pid_session = 0;
        if (ProcessIdToSessionId(entry.th32ProcessID,
                                 &pid_session) == 0) {
            continue;
        }
        if (pid_session == our_session) {
            pids.insert(entry.th32ProcessID);
        }
    } while (Process32NextW(snap, &entry) != 0);
    CloseHandle(snap);
    return pids;
}

struct scan_ctx {
    const std::unordered_set<DWORD>* target_pids = nullptr;
    bool                             panel_found = false;
};

BOOL CALLBACK enum_proc(HWND hwnd, LPARAM lp) {
    auto* ctx = reinterpret_cast<scan_ctx*>(lp);
    if (ctx == nullptr || ctx->target_pids == nullptr) {
        return FALSE;
    }

    DWORD owner_pid = 0;
    if (GetWindowThreadProcessId(hwnd, &owner_pid) == 0 || owner_pid == 0) {
        return TRUE;
    }
    if (ctx->target_pids->count(owner_pid) == 0) {
        return TRUE;
    }

    wchar_t cls[256]{};
    const int cls_len = GetClassNameW(hwnd, cls, 256);
    if (cls_len <= 0) {
        return TRUE;
    }
    if (wcscmp(cls, teamviewer_panel_class) != 0) {
        return TRUE;
    }

    ctx->panel_found = true;
    return FALSE;
}

} // namespace

teamviewer_session_detector::teamviewer_session_detector(
    std::chrono::milliseconds cache_window)
    : cache_window_(cache_window) {}

remote_session_detector::state teamviewer_session_detector::poll() noexcept {
    const auto now = clock::now();
    if (last_poll_.has_value() && (now - *last_poll_) < cache_window_) {
        return cached_;
    }
    last_poll_ = now;
    cached_    = scan_now();
    return cached_;
}

std::string_view
teamviewer_session_detector::last_evidence() const noexcept {
    return last_evidence_;
}

remote_session_detector::state
teamviewer_session_detector::scan_now() noexcept {
    const auto pids = collect_teamviewer_pids_in_our_session();
    if (!pids.has_value()) {
        last_evidence_.clear();
        return state::unknown;
    }
    if (pids->empty()) {
        last_evidence_.clear();
        return state::no_remote;
    }

    scan_ctx ctx{};
    ctx.target_pids = &*pids;
    SetLastError(0);
    const BOOL walk_ok = EnumWindows(&enum_proc,
                                     reinterpret_cast<LPARAM>(&ctx));
    // `EnumWindows` returns 0 both on early callback exit and on real
    // walk failure; distinguish via GetLastError.
    if (walk_ok == 0 && !ctx.panel_found && GetLastError() != 0) {
        last_evidence_.clear();
        return state::unknown;
    }

    if (ctx.panel_found) {
        last_evidence_ = "TeamViewer session active (TV_ControlWin)";
        return state::remote_active;
    }
    last_evidence_.clear();
    return state::no_remote;
}

} // namespace privacy_screen::win::remote
