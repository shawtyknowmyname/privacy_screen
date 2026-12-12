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

} // namespace privacy_screen::win::startup
