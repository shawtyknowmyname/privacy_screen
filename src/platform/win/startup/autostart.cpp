// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/startup/autostart.hpp"

#include <windows.h>

#include <string>
#include <string_view>

namespace privacy_screen::win::startup {

namespace {

constexpr wchar_t task_name[] = L"PrivacyScreen_Autostart";

std::wstring current_exe_path() {
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(),
                                           static_cast<DWORD>(buf.size()));
        if (n == 0) {
            return {};
        }
        if (n < buf.size()) {
            buf.resize(n);
            return buf;
        }
        buf.resize(buf.size() * 2);
        if (buf.size() > 32 * 1024U) {
            return {};
        }
    }
}

std::wstring schtasks_path() {
    wchar_t dir[MAX_PATH];
    const UINT n = GetSystemDirectoryW(dir, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return {};
    }
    std::wstring p = dir;
    p += L"\\schtasks.exe";
    return p;
}

// Wrap arg in double quotes and backslash-escape any inner quote, so
// CreateProcessW's cmdline parser reproduces the arg verbatim in the
// spawned process's argv.
std::wstring quote_arg(std::wstring_view arg) {
    std::wstring out;
    out.reserve(arg.size() + 4);
    out.push_back(L'"');
    for (wchar_t c : arg) {
        if (c == L'"') {
            out.push_back(L'\\');
        }
        out.push_back(c);
    }
    out.push_back(L'"');
    return out;
}

// Returns schtasks.exe's exit code, or 0xFFFFFFFF if the process could
// not be launched. `CREATE_NO_WINDOW` keeps a console window from
// flashing when the user clicks the toggle.
DWORD run_schtasks(std::wstring_view args_tail) noexcept {
    const std::wstring exe = schtasks_path();
    if (exe.empty()) {
        return 0xFFFFFFFFu;
    }

    std::wstring cmdline = quote_arg(exe);
    cmdline.push_back(L' ');
    cmdline.append(args_tail);

    STARTUPINFOW       si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};

    if (!CreateProcessW(exe.c_str(), cmdline.data(),
                        nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW,
                        nullptr, nullptr, &si, &pi)) {
        return 0xFFFFFFFFu;
    }

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code = 0xFFFFFFFFu;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return exit_code;
}

} // namespace

bool autostart::is_enabled() noexcept {
    std::wstring args = L"/query /tn ";
    args += quote_arg(task_name);
    return run_schtasks(args) == 0;
}

bool autostart::set_enabled(bool enabled) noexcept {
    if (enabled) {
        const auto exe = current_exe_path();
        if (exe.empty()) {
            return false;
        }

        // The task action is the quoted exe path; Task Scheduler stores it
        // verbatim and re-quotes it when launching.
        std::wstring args = L"/create /tn ";
        args += quote_arg(task_name);
        args += L" /tr ";
        args += quote_arg(quote_arg(exe));
        args += L" /sc ONLOGON /rl HIGHEST /f";
        return run_schtasks(args) == 0;
    }

    std::wstring args = L"/delete /tn ";
    args += quote_arg(task_name);
    args += L" /f";
    const DWORD rc = run_schtasks(args);
    // schtasks /delete exits non-zero when the task is already absent,
    // which is the state we want.
    return rc == 0 || rc == 1;
}

} // namespace privacy_screen::win::startup
