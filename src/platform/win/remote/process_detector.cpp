// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/remote/process_detector.hpp"

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cwctype>
#include <utility>

namespace privacy_screen::win::remote {

namespace {

std::wstring to_lower_wide(std::wstring_view s) {
    std::wstring out;
    out.reserve(s.size());
    for (wchar_t ch : s) {
        out.push_back(static_cast<wchar_t>(std::towlower(ch)));
    }
    return out;
}

std::wstring utf8_to_lower_wide(const std::string& s) {
    if (s.empty()) {
        return {};
    }
    const int need = MultiByteToWideChar(CP_UTF8, 0,
                                         s.data(), static_cast<int>(s.size()),
                                         nullptr, 0);
    if (need <= 0) {
        return {};
    }
    std::wstring wide(static_cast<std::size_t>(need), L'\0');
    const int written = MultiByteToWideChar(CP_UTF8, 0,
                                            s.data(), static_cast<int>(s.size()),
                                            wide.data(), need);
    if (written <= 0) {
        return {};
    }
    return to_lower_wide(wide);
}

std::string wide_to_utf8(std::wstring_view s) {
    if (s.empty()) {
        return {};
    }
    const int need = WideCharToMultiByte(CP_UTF8, 0,
                                         s.data(), static_cast<int>(s.size()),
                                         nullptr, 0, nullptr, nullptr);
    if (need <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(need), '\0');
    const int written = WideCharToMultiByte(CP_UTF8, 0,
                                            s.data(), static_cast<int>(s.size()),
                                            out.data(), need, nullptr, nullptr);
    if (written <= 0) {
        return {};
    }
    return out;
}

} // namespace

process_detector::process_detector(std::vector<std::string> watched,
                                   std::chrono::milliseconds cache_window)
    : cache_window_(cache_window) {
    set_watched(std::move(watched));
}

void process_detector::set_watched(std::vector<std::string> watched) {
    watched_lower_.clear();
    watched_lower_.reserve(watched.size());
    for (const auto& name : watched) {
        if (name.empty()) {
            continue;
        }
        watched_lower_.emplace_back(utf8_to_lower_wide(name));
    }
    // Invalidate cache so the new watchlist is observed on the next poll.
    last_poll_.reset();
    cached_        = state::unknown;
    last_evidence_.clear();
}

remote_session_detector::state process_detector::poll() noexcept {
    const auto now = clock::now();
    if (last_poll_.has_value() && (now - *last_poll_) < cache_window_) {
        return cached_;
    }
    last_poll_ = now;
    cached_    = scan_now();
    return cached_;
}

std::string_view process_detector::last_evidence() const noexcept {
    return last_evidence_;
}

remote_session_detector::state process_detector::scan_now() noexcept {
    if (watched_lower_.empty()) {
        last_evidence_.clear();
        return state::no_remote;
    }

    DWORD our_session = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &our_session) == 0) {
        last_evidence_.clear();
        return state::unknown;
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        last_evidence_.clear();
        return state::unknown;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    if (Process32FirstW(snap, &entry) == 0) {
        const DWORD err = GetLastError();
        CloseHandle(snap);
        last_evidence_.clear();
        return (err == ERROR_NO_MORE_FILES) ? state::no_remote : state::unknown;
    }

    state result = state::no_remote;
    do {
        DWORD pid_session = 0;
        if (ProcessIdToSessionId(entry.th32ProcessID, &pid_session) == 0) {
            continue;
        }
        if (pid_session != our_session) {
            continue;
        }
        const std::wstring lower_name = to_lower_wide(entry.szExeFile);
        const auto it = std::find(watched_lower_.begin(),
                                  watched_lower_.end(),
                                  lower_name);
        if (it != watched_lower_.end()) {
            last_evidence_ = wide_to_utf8(entry.szExeFile);
            result         = state::remote_active;
            break;
        }
    } while (Process32NextW(snap, &entry) != 0);

    CloseHandle(snap);
    if (result != state::remote_active) {
        last_evidence_.clear();
    }
    return result;
}

} // namespace privacy_screen::win::remote
