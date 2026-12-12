// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/system/session_processes.hpp"

#include "platform/win/common/hresult.hpp"

namespace privacy_screen::win::system {

void session_process_list::deleter::operator()(WTS_PROCESS_INFOW* entries) const noexcept {
    WTSFreeMemoryExW(WTSTypeProcessInfoLevel0, entries, count);
}

std::expected<session_process_list, HRESULT> enumerate_session_processes() noexcept {
    DWORD session = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &session) == 0) {
        return std::unexpected(last_error_hresult());
    }

    DWORD              level   = 0;
    WTS_PROCESS_INFOW* entries = nullptr;
    DWORD              count   = 0;
    if (WTSEnumerateProcessesExW(WTS_CURRENT_SERVER_HANDLE, &level, session,
                                 reinterpret_cast<LPWSTR*>(&entries), &count)
        == 0) {
        return std::unexpected(last_error_hresult());
    }
    return session_process_list{
        std::unique_ptr<WTS_PROCESS_INFOW, session_process_list::deleter>{entries, {count}}};
}

} // namespace privacy_screen::win::system
