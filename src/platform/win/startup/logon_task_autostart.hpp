// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/common/background_worker.hpp"
#include "platform/win/startup/logon_tasks.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace privacy_screen::win::startup {

struct autostart_task_names {
    std::wstring current = L"Privacy Screen";

    /// The name of the task that versions before 1.1.0 registered.
    std::wstring legacy = L"PrivacyScreen_Autostart";
};

/// Starts the app when the user signs in, through a scheduled task that runs it with highest
/// privileges. The app counts as starting with Windows only when the task starts this very exe, so
/// a copy moved elsewhere reads as off until it is turned on again.
///
/// Task Scheduler is driven on the background worker, so these calls return at once; the answer
/// comes back on the owner's thread. Call on the owner's thread.
class logon_task_autostart {
public:
    /// Whether the app starts with Windows, or empty when that could not be found out or changed.
    using result_handler = std::move_only_function<void(std::optional<bool>) noexcept>;

    /// `program` is the path of this exe.
    logon_task_autostart(background_worker& worker, std::unique_ptr<logon_tasks> tasks,
                         std::wstring program, autostart_task_names names = {});

    logon_task_autostart(const logon_task_autostart&)            = delete;
    logon_task_autostart(logon_task_autostart&&)                 = delete;
    logon_task_autostart& operator=(const logon_task_autostart&) = delete;
    logon_task_autostart& operator=(logon_task_autostart&&)      = delete;
    ~logon_task_autostart()                                      = default;

    /// Moves a task that an earlier version registered under the old name to the current one, with
    /// the settings this version gives it. The task keeps the program it starts.
    void migrate_legacy_task() noexcept;

    /// Finds out whether the app starts with Windows. Returns false, and never calls `done`, when
    /// the request could not be queued.
    [[nodiscard]] bool query(result_handler done) noexcept;

    /// Registers the task for this exe or removes it. Returns false, and never calls `done`, when
    /// the request could not be queued.
    [[nodiscard]] bool set_enabled(bool enabled, result_handler done) noexcept;

private:
    struct task;

    [[nodiscard]] bool send(std::optional<bool> (task::*step)() noexcept,
                            result_handler done) noexcept;

    background_worker&    worker_;
    std::shared_ptr<task> task_;
};

} // namespace privacy_screen::win::startup
