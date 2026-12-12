// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/startup/logon_tasks.hpp"

#include <string>
#include <string_view>

namespace privacy_screen::win::startup {

/// Logon tasks in the root folder of Task Scheduler. Registering a task with highest privileges
/// takes an elevated process.
class task_scheduler final : public logon_tasks {
public:
    [[nodiscard]] std::expected<std::optional<std::wstring>, HRESULT>
    program(std::wstring_view name) noexcept override;

    [[nodiscard]] std::expected<void, HRESULT>
    register_task(std::wstring_view name, std::wstring_view program) noexcept override;

    [[nodiscard]] std::expected<void, HRESULT>
    delete_task(std::wstring_view name) noexcept override;
};

/// Task Scheduler XML that starts `program` with highest privileges when the user with the string
/// SID `user_sid` signs in.
///
/// The settings are spelled out because the defaults suit maintenance jobs, not an app that runs
/// for the whole session: they keep the task from starting on battery power, stop it when a laptop
/// is unplugged and end it after three days.
[[nodiscard]] std::wstring logon_task_xml(std::wstring_view program, std::wstring_view user_sid);

/// `text` with the characters that XML reserves replaced by entities.
[[nodiscard]] std::wstring escape_xml(std::wstring_view text);

/// `command` without the pair of double quotes around it, if it has them. Tools such as `schtasks`
/// store the program of a task quoted.
[[nodiscard]] std::wstring_view unquoted(std::wstring_view command) noexcept;

} // namespace privacy_screen::win::startup
