// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/autostart.hpp"
#include "platform/win/common/background_worker.hpp"
#include "platform/win/startup/logon_tasks.hpp"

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
/// privileges. The app counts as starting with Windows only when the task starts this very exe.
/// Another copy that still exists keeps the task until the option is turned on here, so a copy run
/// once from elsewhere does not take over.
///
/// Task Scheduler is driven on the background worker, so these calls return at once; the answer
/// comes back on the owner's thread. Call on the owner's thread.
class logon_task_autostart final : public core::ports::autostart {
public:
    /// `program` is the path of this exe.
    logon_task_autostart(background_worker& worker, std::unique_ptr<logon_tasks> tasks,
                         std::wstring program, autostart_task_names names = {});

    logon_task_autostart(const logon_task_autostart&)            = delete;
    logon_task_autostart(logon_task_autostart&&)                 = delete;
    logon_task_autostart& operator=(const logon_task_autostart&) = delete;
    logon_task_autostart& operator=(logon_task_autostart&&)      = delete;
    ~logon_task_autostart() override                             = default;

    /// Brings the task in line with this exe; call once at startup. A task that an earlier version
    /// registered under the old name moves to the current one, with the settings this version gives
    /// it and the program it started. A task whose program is gone, because that copy was moved or
    /// deleted, then starts this exe instead.
    void update_task() noexcept;

    [[nodiscard]] bool query(result_handler done) noexcept override;

    /// Registers the task for this exe or removes it.
    [[nodiscard]] bool set_enabled(bool enabled, result_handler done) noexcept override;

private:
    struct task;

    [[nodiscard]] bool send(std::optional<bool> (task::*step)() noexcept,
                            result_handler done) noexcept;

    background_worker&    worker_;
    std::shared_ptr<task> task_;
};

} // namespace privacy_screen::win::startup
