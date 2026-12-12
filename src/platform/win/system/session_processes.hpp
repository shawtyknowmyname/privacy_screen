// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>
#include <wtsapi32.h>

#include <expected>
#include <memory>
#include <span>
#include <utility>

namespace privacy_screen::win::system {

/// Processes of one session as the terminal services enumeration reports them, owned until the
/// list is destroyed.
class session_process_list {
public:
    [[nodiscard]] std::span<const WTS_PROCESS_INFOW> entries() const noexcept {
        return {entries_.get(), entries_.get_deleter().count};
    }

private:
    struct deleter {
        DWORD count = 0;
        void  operator()(WTS_PROCESS_INFOW* entries) const noexcept;
    };

    explicit session_process_list(std::unique_ptr<WTS_PROCESS_INFOW, deleter> entries) noexcept
        : entries_(std::move(entries)) {}

    friend std::expected<session_process_list, HRESULT> enumerate_session_processes() noexcept;

    std::unique_ptr<WTS_PROCESS_INFOW, deleter> entries_;
};

/// Processes of the session the calling process runs in. The enumeration filters by session
/// without opening any process, which matters because `ProcessIdToSessionId` is denied for some,
/// such as `dwm.exe`, even to an elevated caller.
[[nodiscard]] std::expected<session_process_list, HRESULT> enumerate_session_processes() noexcept;

} // namespace privacy_screen::win::system
