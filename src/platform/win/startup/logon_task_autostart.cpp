// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/startup/logon_task_autostart.hpp"

#include "core/logging/log.hpp"
#include "platform/win/common/hresult.hpp"

#include <windows.h>

#include <new>
#include <string_view>
#include <utility>

namespace privacy_screen::win::startup {

namespace {

bool same_path(std::wstring_view left, std::wstring_view right) noexcept {
    return CompareStringOrdinal(left.data(), static_cast<int>(left.size()), right.data(),
                                static_cast<int>(right.size()), TRUE)
           == CSTR_EQUAL;
}

} // namespace

// Used only by jobs on the worker, which run one at a time.
struct logon_task_autostart::task {
    task(std::unique_ptr<logon_tasks> source, std::wstring exe,
         autostart_task_names task_names) noexcept
        : tasks(std::move(source)),
          program(std::move(exe)),
          names(std::move(task_names)) {}

    void migrate() noexcept {
        const auto legacy = tasks->program(names.legacy);
        if (!legacy) {
            core::logging::warning(
                "The autostart task of an earlier version could not be read ({})",
                hresult_text{legacy.error()});
            return;
        }
        if (!*legacy) {
            return;
        }
        const auto current = tasks->program(names.current);
        if (!current) {
            core::logging::warning("The autostart task could not be read ({})",
                                   hresult_text{current.error()});
            return;
        }
        if (!*current) {
            if (const auto moved = tasks->register_task(names.current, **legacy); !moved) {
                core::logging::warning(
                    "The autostart task of an earlier version could not be replaced ({})",
                    hresult_text{moved.error()});
                return;
            }
        }
        if (remove_legacy()) {
            core::logging::info("Replaced the autostart task of an earlier version");
        }
    }

    std::optional<bool> query() noexcept {
        if (!knows_program()) {
            return std::nullopt;
        }
        for (const std::wstring* name : {&names.current, &names.legacy}) {
            const auto found = tasks->program(*name);
            if (!found) {
                core::logging::warning(
                    "Could not find out whether the app starts with Windows ({})",
                    hresult_text{found.error()});
                return std::nullopt;
            }
            if (*found && same_path(**found, program)) {
                return true;
            }
        }
        return false;
    }

    std::optional<bool> enable() noexcept {
        if (!knows_program()) {
            return std::nullopt;
        }
        if (const auto registered = tasks->register_task(names.current, program); !registered) {
            core::logging::warning("Start with Windows could not be turned on ({})",
                                   hresult_text{registered.error()});
            return std::nullopt;
        }
        // Left in place, the earlier version's task would race this one at sign-in.
        (void)remove_legacy();
        core::logging::info("Start with Windows turned on");
        return true;
    }

    std::optional<bool> disable() noexcept {
        for (const std::wstring* name : {&names.current, &names.legacy}) {
            if (const auto deleted = tasks->delete_task(*name); !deleted) {
                core::logging::warning("Start with Windows could not be turned off ({})",
                                       hresult_text{deleted.error()});
                return std::nullopt;
            }
        }
        core::logging::info("Start with Windows turned off");
        return false;
    }

    bool remove_legacy() noexcept {
        const auto deleted = tasks->delete_task(names.legacy);
        if (!deleted) {
            core::logging::warning(
                "The autostart task of an earlier version could not be removed ({})",
                hresult_text{deleted.error()});
        }
        return deleted.has_value();
    }

    [[nodiscard]] bool knows_program() const noexcept {
        if (program.empty()) {
            core::logging::warning(
                "The path of the app is unknown, so it cannot start with Windows");
            return false;
        }
        return true;
    }

    std::unique_ptr<logon_tasks> tasks;
    std::wstring                 program;
    autostart_task_names         names;
};

logon_task_autostart::logon_task_autostart(background_worker&           worker,
                                           std::unique_ptr<logon_tasks> tasks, std::wstring program,
                                           autostart_task_names names)
    : worker_(worker),
      task_(std::make_shared<task>(std::move(tasks), std::move(program), std::move(names))) {}

void logon_task_autostart::migrate_legacy_task() noexcept {
    bool queued = false;
    try {
        queued = worker_.post([target = task_]() noexcept {
            target->migrate();
            return background_worker::completion{};
        });
    } catch (const std::bad_alloc&) {
        queued = false;
    }
    if (!queued) {
        core::logging::error("The autostart task of an earlier version could not be checked");
    }
}

bool logon_task_autostart::query(result_handler done) noexcept {
    return send(&task::query, std::move(done));
}

bool logon_task_autostart::set_enabled(bool enabled, result_handler done) noexcept {
    return send(enabled ? &task::enable : &task::disable, std::move(done));
}

bool logon_task_autostart::send(std::optional<bool> (task::*step)() noexcept,
                                result_handler done) noexcept {
    bool queued = false;
    try {
        queued = worker_.post([target = task_, step, done = std::move(done)]() mutable noexcept
                                  -> background_worker::completion {
            const std::optional<bool> result = ((*target).*step)();
            if (!done) {
                return {};
            }
            try {
                return [done = std::move(done), result]() mutable noexcept {
                    done(result);
                };
            } catch (const std::bad_alloc&) {
                core::logging::error("The Start with Windows result was lost for lack of memory");
                return {};
            }
        });
    } catch (const std::bad_alloc&) {
        queued = false;
    }
    if (!queued) {
        core::logging::error("The Start with Windows request could not be queued");
    }
    return queued;
}

} // namespace privacy_screen::win::startup
