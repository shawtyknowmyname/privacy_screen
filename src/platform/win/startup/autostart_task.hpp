// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <string>
#include <string_view>

namespace privacy_screen::win::startup {

/// Task Scheduler XML that starts `exe_path` with highest privileges when the
/// user with the string SID `user_sid` signs in.
///
/// The settings are spelled out because the defaults suit maintenance jobs,
/// not an app that runs for the whole session: they keep the task from
/// starting on battery power, stop it when a laptop is unplugged and end it
/// after three days.
[[nodiscard]] std::wstring autostart_task_xml(std::wstring_view exe_path,
                                              std::wstring_view user_sid);

/// `text` with the characters that XML reserves replaced by entities.
[[nodiscard]] std::wstring escape_xml(std::wstring_view text);

/// Registers the task `name` in the root folder, or replaces its definition,
/// so that it starts this exe for the current user. A running instance of the
/// task keeps running. Registering a task with highest privileges takes an
/// elevated caller.
[[nodiscard]] bool register_autostart_task(std::wstring_view name) noexcept;

[[nodiscard]] bool autostart_task_exists(std::wstring_view name) noexcept;

/// Succeeds when the task is gone, including when it never existed.
[[nodiscard]] bool delete_autostart_task(std::wstring_view name) noexcept;

} // namespace privacy_screen::win::startup
