// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/startup/autostart.hpp"

#include "platform/win/startup/autostart_task.hpp"

namespace privacy_screen::win::startup {

namespace {

constexpr wchar_t task_name[] = L"PrivacyScreen_Autostart";

} // namespace

bool autostart::is_enabled() noexcept {
    return autostart_task_exists(task_name);
}

bool autostart::set_enabled(bool enabled) noexcept {
    return enabled ? register_autostart_task(task_name)
                   : delete_autostart_task(task_name);
}

bool autostart::refresh() noexcept {
    if (!is_enabled()) {
        return false;
    }
    // Replaces the definition of a task registered with settings that stop
    // the app on battery power and after three days. A failure leaves the old
    // task in place, which still starts the app.
    (void)register_autostart_task(task_name);
    return true;
}

} // namespace privacy_screen::win::startup
