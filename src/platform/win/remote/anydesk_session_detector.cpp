// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/remote/anydesk_session_detector.hpp"

#include "platform/win/remote/detail/anydesk_class_match.hpp"

#include <windows.h>
#include <tlhelp32.h>

#include <optional>
#include <unordered_set>

namespace privacy_screen::win::remote {

namespace {

constexpr wchar_t anydesk_exe_name[] = L"anydesk.exe";

std::optional<std::unordered_set<DWORD>>
collect_anydesk_pids_in_our_session() noexcept {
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
        if (_wcsicmp(entry.szExeFile, anydesk_exe_name) != 0) {
            continue;
        }
        DWORD pid_session = 0;
        if (ProcessIdToSessionId(entry.th32ProcessID, &pid_session) == 0) {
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
    bool                             active_session_found = false;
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
    const std::wstring_view cls_view{cls, static_cast<std::size_t>(cls_len)};

    if (detail::is_anydesk_session_class(cls_view)) {
        ctx->active_session_found = true;
        return FALSE;
    }

    return TRUE;
}

} // namespace

anydesk_session_detector::anydesk_session_detector(
    std::chrono::milliseconds cache_window)
    : cache_window_(cache_window) {}

remote_session_detector::state anydesk_session_detector::poll() noexcept {
    const auto now = clock::now();
    if (last_poll_.has_value() && (now - *last_poll_) < cache_window_) {
        return cached_;
    }
    last_poll_ = now;
    cached_    = scan_now();
    return cached_;
}

std::string_view anydesk_session_detector::last_evidence() const noexcept {
    return last_evidence_;
}

remote_session_detector::state anydesk_session_detector::scan_now() noexcept {
    const auto pids = collect_anydesk_pids_in_our_session();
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
    if (walk_ok == 0 && !ctx.active_session_found && GetLastError() != 0) {
        last_evidence_.clear();
        return state::unknown;
    }

    if (ctx.active_session_found) {
        last_evidence_ = "AnyDesk session";
        return state::remote_active;
    }
    last_evidence_.clear();
    return state::no_remote;
}

} // namespace privacy_screen::win::remote
