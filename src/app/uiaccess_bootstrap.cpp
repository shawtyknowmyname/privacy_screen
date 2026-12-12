// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "app/uiaccess_bootstrap.hpp"

#include <windows.h>
#include <tlhelp32.h>

#include <wil/resource.h>

#include <cwchar>
#include <expected>
#include <string>

namespace privacy_screen::app::uiaccess {

namespace {

using token_result = std::expected<wil::unique_handle, DWORD>;

constexpr wchar_t respawn_marker[] = L"PRIVACY_SCREEN_UIACCESS_SPAWNED";

[[nodiscard]] std::unexpected<DWORD> last_error() noexcept {
    return std::unexpected(GetLastError());
}

[[nodiscard]] bootstrap_report failed(DWORD error) noexcept {
    return {.result = bootstrap_result::failed, .win32_error = error};
}

[[nodiscard]] bool query_session_id(HANDLE token, DWORD& session_id) noexcept {
    DWORD returned = 0;
    return GetTokenInformation(token, TokenSessionId, &session_id, sizeof(session_id), &returned)
        != 0;
}

// `SetTokenInformation(TokenUIAccess)` demands `SE_TCB_NAME`, which even administrators lack.
// Winlogon of the same session always holds it, so its token is borrowed for impersonation.
[[nodiscard]] token_result duplicate_winlogon_token(DWORD session_id) noexcept {
    PRIVILEGE_SET tcb{};
    tcb.PrivilegeCount = 1;
    tcb.Control        = PRIVILEGE_SET_ALL_NECESSARY;
    if (LookupPrivilegeValueW(nullptr, SE_TCB_NAME, &tcb.Privilege[0].Luid) == 0) {
        return last_error();
    }

    wil::unique_tool_help_snapshot snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snapshot) {
        return last_error();
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot.get(), &entry); more != 0;
         more      = Process32NextW(snapshot.get(), &entry)) {
        if (_wcsicmp(entry.szExeFile, L"winlogon.exe") != 0) {
            continue;
        }

        wil::unique_handle process(
            OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID));
        wil::unique_handle token;
        if (!process
            || OpenProcessToken(process.get(), TOKEN_QUERY | TOKEN_DUPLICATE, token.put()) == 0) {
            continue;
        }

        BOOL  has_tcb       = FALSE;
        DWORD token_session = 0;
        if (PrivilegeCheck(token.get(), &tcb, &has_tcb) == 0 || has_tcb == 0
            || !query_session_id(token.get(), token_session) || token_session != session_id) {
            continue;
        }

        wil::unique_handle duplicate;
        if (DuplicateTokenEx(token.get(), TOKEN_IMPERSONATE, nullptr, SecurityImpersonation,
                             TokenImpersonation, duplicate.put())
            == 0) {
            return last_error();
        }
        return duplicate;
    }

    return std::unexpected<DWORD>(ERROR_NOT_FOUND);
}

[[nodiscard]] token_result build_uiaccess_token() noexcept {
    wil::unique_handle self_token;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_DUPLICATE, self_token.put())
        == 0) {
        return last_error();
    }

    DWORD session_id = 0;
    if (!query_session_id(self_token.get(), session_id)) {
        return last_error();
    }

    auto winlogon_token = duplicate_winlogon_token(session_id);
    if (!winlogon_token) {
        return std::unexpected(winlogon_token.error());
    }

    if (SetThreadToken(nullptr, winlogon_token->get()) == 0) {
        return last_error();
    }
    const auto revert = wil::scope_exit([]() noexcept { RevertToSelf(); });

    constexpr DWORD rights =
        TOKEN_QUERY | TOKEN_DUPLICATE | TOKEN_ASSIGN_PRIMARY | TOKEN_ADJUST_DEFAULT;
    wil::unique_handle ui_token;
    if (DuplicateTokenEx(self_token.get(), rights, nullptr, SecurityAnonymous, TokenPrimary,
                         ui_token.put())
        == 0) {
        return last_error();
    }

    BOOL enable = TRUE;
    if (SetTokenInformation(ui_token.get(), TokenUIAccess, &enable, sizeof(enable)) == 0) {
        return last_error();
    }
    return ui_token;
}

} // namespace

bool is_uiaccess_enabled() noexcept {
    wil::unique_handle token;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, token.put()) == 0) {
        return false;
    }

    BOOL  flag     = FALSE;
    DWORD returned = 0;
    return GetTokenInformation(token.get(), TokenUIAccess, &flag, sizeof(flag), &returned) != 0
        && flag != 0;
}

bootstrap_report prepare() noexcept {
    if (is_uiaccess_enabled()) {
        // The child inherits the marker; clearing it keeps a later `prepare()` from misreading it.
        SetEnvironmentVariableW(respawn_marker, nullptr);
        return {.result = bootstrap_result::already_granted};
    }

    // The marker without UIAccess means AppInfo stripped the flag from the child (policy, unsigned
    // binary). Relaunching again would spawn processes endlessly.
    if (GetEnvironmentVariableW(respawn_marker, nullptr, 0) != 0) {
        SetEnvironmentVariableW(respawn_marker, nullptr);
        return failed(ERROR_ELEVATION_REQUIRED);
    }

    auto ui_token = build_uiaccess_token();
    if (!ui_token) {
        return failed(ui_token.error());
    }

    // An absolute path keeps `CreateProcessAsUserW` away from the executable search order.
    wchar_t     exe_path[MAX_PATH]{};
    const DWORD exe_length = GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    if (exe_length == 0 || exe_length >= MAX_PATH) {
        return failed(GetLastError());
    }

    // `CreateProcessAsUserW` may write into the command line, and `GetCommandLineW` points into
    // the PEB.
    std::wstring command_line(GetCommandLineW());

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    GetStartupInfoW(&startup);

    SetEnvironmentVariableW(respawn_marker, L"1");
    wil::unique_process_information child;
    const BOOL  created      = CreateProcessAsUserW(ui_token->get(), exe_path, command_line.data(),
                                                    nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                                                    &startup, &child);
    const DWORD create_error = GetLastError();
    SetEnvironmentVariableW(respawn_marker, nullptr);

    if (created == 0) {
        return failed(create_error);
    }
    return {.result = bootstrap_result::restarted_with_uiaccess};
}

} // namespace privacy_screen::app::uiaccess
