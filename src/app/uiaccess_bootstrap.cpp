// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "app/uiaccess_bootstrap.hpp"

#include <windows.h>
#include <tlhelp32.h>

#include <string>
#include <wchar.h>

namespace privacy_screen::app::uiaccess {

namespace {

/// Returns a duplicated impersonation token from Winlogon in the given
/// session. Winlogon has `SE_TCB_NAME`, which `SetTokenInformation
/// (TokenUIAccess)` requires. Caller owns and must close `out_token`.
DWORD duplicate_winlogon_token(DWORD session_id, HANDLE& out_token) noexcept {
    out_token = nullptr;

    PRIVILEGE_SET tcb_set{};
    tcb_set.PrivilegeCount = 1;
    tcb_set.Control        = PRIVILEGE_SET_ALL_NECESSARY;
    if (LookupPrivilegeValueW(nullptr, SE_TCB_NAME, &tcb_set.Privilege[0].Luid) == 0) {
        return GetLastError();
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return GetLastError();
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    DWORD result = ERROR_NOT_FOUND;
    if (Process32FirstW(snap, &entry) != 0) {
        do {
            if (_wcsicmp(entry.szExeFile, L"winlogon.exe") != 0) {
                continue;
            }

            HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                         FALSE, entry.th32ProcessID);
            if (process == nullptr) {
                continue;
            }

            HANDLE token = nullptr;
            if (OpenProcessToken(process, TOKEN_QUERY | TOKEN_DUPLICATE, &token)) {
                BOOL has_tcb = FALSE;
                if (PrivilegeCheck(token, &tcb_set, &has_tcb) != 0 && has_tcb != 0) {
                    DWORD proc_session = 0;
                    DWORD returned     = 0;
                    if (GetTokenInformation(token, TokenSessionId, &proc_session,
                                            sizeof(proc_session), &returned) != 0
                     && proc_session == session_id) {
                        if (DuplicateTokenEx(token, TOKEN_IMPERSONATE, nullptr,
                                             SecurityImpersonation, TokenImpersonation,
                                             &out_token) != 0) {
                            result = ERROR_SUCCESS;
                        } else {
                            result = GetLastError();
                        }
                    }
                }
                CloseHandle(token);
            }
            CloseHandle(process);

            if (result != ERROR_NOT_FOUND) {
                break;
            }
        } while (Process32NextW(snap, &entry) != 0);
    }

    CloseHandle(snap);
    return result;
}

/// Builds a primary token copy of our identity with `TokenUIAccess=TRUE`;
/// the caller relaunches via `CreateProcessAsUser`.
DWORD build_uiaccess_token(HANDLE& out_token) noexcept {
    out_token = nullptr;

    HANDLE self_token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(),
                          TOKEN_QUERY | TOKEN_DUPLICATE,
                          &self_token)) {
        return GetLastError();
    }

    DWORD session_id = 0;
    DWORD returned   = 0;
    if (GetTokenInformation(self_token, TokenSessionId, &session_id,
                            sizeof(session_id), &returned) == 0) {
        const DWORD err = GetLastError();
        CloseHandle(self_token);
        return err;
    }

    HANDLE winlogon_token = nullptr;
    DWORD  err = duplicate_winlogon_token(session_id, winlogon_token);
    if (err != ERROR_SUCCESS) {
        CloseHandle(self_token);
        return err;
    }

    // Impersonate winlogon so SetTokenInformation(TokenUIAccess) is
    // accepted; without SE_TCB_NAME it is denied even for administrators.
    if (SetThreadToken(nullptr, winlogon_token) == 0) {
        err = GetLastError();
        CloseHandle(winlogon_token);
        CloseHandle(self_token);
        return err;
    }

    HANDLE ui_token = nullptr;
    constexpr DWORD rights = TOKEN_QUERY | TOKEN_DUPLICATE
                            | TOKEN_ASSIGN_PRIMARY | TOKEN_ADJUST_DEFAULT;
    if (DuplicateTokenEx(self_token, rights, nullptr,
                         SecurityAnonymous, TokenPrimary, &ui_token) == 0) {
        err = GetLastError();
    } else {
        BOOL enable = TRUE;
        if (SetTokenInformation(ui_token, TokenUIAccess,
                                &enable, sizeof(enable)) == 0) {
            err = GetLastError();
            CloseHandle(ui_token);
        } else {
            err = ERROR_SUCCESS;
            out_token = ui_token;
        }
    }

    RevertToSelf();
    CloseHandle(winlogon_token);
    CloseHandle(self_token);
    return err;
}

bool read_uiaccess_flag(BOOL& out_flag) noexcept {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }
    DWORD returned = 0;
    const BOOL ok  = GetTokenInformation(token, TokenUIAccess, &out_flag,
                                         sizeof(out_flag), &returned);
    CloseHandle(token);
    return ok != 0;
}

} // namespace

bool is_uiaccess_enabled() noexcept {
    BOOL flag = FALSE;
    return read_uiaccess_flag(flag) && flag != 0;
}

bootstrap_report prepare() noexcept {
    bootstrap_report report{};

    static constexpr wchar_t respawn_marker[] = L"PRIVACY_SCREEN_UIACCESS_SPAWNED";

    BOOL have_uiaccess = FALSE;
    if (read_uiaccess_flag(have_uiaccess) && have_uiaccess != 0) {
        // Clear the inherited marker so a later prepare() cannot see it stale.
        SetEnvironmentVariableW(respawn_marker, nullptr);
        report.result = bootstrap_result::already_granted;
        return report;
    }

    // Respawn guard: marker present without UIAccess means AppInfo stripped
    // the flag (policy, unsigned binary). Elevating again would fork endlessly.
    if (GetEnvironmentVariableW(respawn_marker, nullptr, 0) != 0) {
        SetEnvironmentVariableW(respawn_marker, nullptr);
        report.result      = bootstrap_result::failed;
        report.win32_error = ERROR_ELEVATION_REQUIRED;
        return report;
    }

    HANDLE ui_token = nullptr;
    const DWORD err = build_uiaccess_token(ui_token);
    if (err != ERROR_SUCCESS || ui_token == nullptr) {
        report.result      = bootstrap_result::failed;
        report.win32_error = err;
        return report;
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    GetStartupInfoW(&si);

    // Pass an absolute exe path so CreateProcessAsUserW cannot fall back
    // to the shell search order (DLL/exe hijacking target).
    wchar_t exe_path[MAX_PATH]{};
    const DWORD exe_len = GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    if (exe_len == 0 || exe_len >= MAX_PATH) {
        CloseHandle(ui_token);
        report.result      = bootstrap_result::failed;
        report.win32_error = GetLastError();
        return report;
    }

    // CreateProcess* may mutate lpCommandLine; GetCommandLineW points into
    // the PEB. Copy to a writable buffer.
    std::wstring command_line(GetCommandLineW());

    SetEnvironmentVariableW(respawn_marker, L"1");

    PROCESS_INFORMATION pi{};
    const BOOL created = CreateProcessAsUserW(ui_token,
                                              exe_path,
                                              command_line.data(),
                                              nullptr,
                                              nullptr,
                                              FALSE,
                                              0,
                                              nullptr,
                                              nullptr,
                                              &si,
                                              &pi);

    SetEnvironmentVariableW(respawn_marker, nullptr);

    if (created == 0) {
        report.result      = bootstrap_result::failed;
        report.win32_error = GetLastError();
        CloseHandle(ui_token);
        return report;
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(ui_token);

    report.result = bootstrap_result::restarted_with_uiaccess;
    return report;
}

} // namespace privacy_screen::app::uiaccess
