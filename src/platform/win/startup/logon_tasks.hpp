// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <expected>
#include <optional>
#include <string>
#include <string_view>

namespace privacy_screen::win::startup {

/// Scheduled tasks that start a program with highest privileges when the current user signs in.
/// Calls may block, so they run on the background worker, and the calling thread must have joined
/// a COM apartment.
class logon_tasks {
public:
    logon_tasks()                              = default;
    logon_tasks(const logon_tasks&)            = delete;
    logon_tasks(logon_tasks&&)                 = delete;
    logon_tasks& operator=(const logon_tasks&) = delete;
    logon_tasks& operator=(logon_tasks&&)      = delete;
    virtual ~logon_tasks()                     = default;

    /// The path of the program the task `name` starts, without quotes. Empty when there is no such
    /// task; an empty path when the task starts no program.
    [[nodiscard]] virtual std::expected<std::optional<std::wstring>, HRESULT>
    program(std::wstring_view name) noexcept = 0;

    /// Creates the task `name`, or replaces its definition, so that it starts `program`. A running
    /// instance of the task keeps running.
    [[nodiscard]] virtual std::expected<void, HRESULT>
    register_task(std::wstring_view name, std::wstring_view program) noexcept = 0;

    /// Succeeds when the task is gone, including when it never existed.
    [[nodiscard]] virtual std::expected<void, HRESULT>
    delete_task(std::wstring_view name) noexcept = 0;
};

} // namespace privacy_screen::win::startup
