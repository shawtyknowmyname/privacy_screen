// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/settings/registry_settings_store.hpp"

#include "platform/win/settings/registry_helpers.hpp"

#include <utility>

namespace privacy_screen::win::settings {

namespace {

constexpr wchar_t default_root_subpath[] = L"Software\\privacy_screen";
constexpr wchar_t sub_transitions[]      = L"Transitions";
constexpr wchar_t sub_auto_detect[]      = L"AutoDetect";
constexpr wchar_t sub_indicator[]        = L"Indicator";
constexpr wchar_t sub_startup[]          = L"Startup";

namespace vn {
constexpr wchar_t mode[]                       = L"Mode";
constexpr wchar_t transitions_arming_ms[]      = L"ArmingMs";
constexpr wchar_t transitions_disarming_ms[]   = L"DisarmingMs";
constexpr wchar_t auto_activate_delay_ms[]     = L"ActivateDelayMs";
constexpr wchar_t auto_deactivate_delay_ms[]   = L"DeactivateDelayMs";
constexpr wchar_t auto_processes[]             = L"Processes";
constexpr wchar_t indicator_enabled[]          = L"Enabled";
constexpr wchar_t startup_start_with_windows[] = L"StartWithWindows";
} // namespace vn

} // namespace

registry_settings_store::registry_settings_store()
    : root_subpath_(default_root_subpath) {
    (void)load();
}

registry_settings_store::registry_settings_store(std::wstring hkcu_subpath)
    : root_subpath_(std::move(hkcu_subpath)) {
    (void)load();
}

bool registry_settings_store::load() {
    // Read-only: on first launch nothing is created and the struct
    // defaults flow through.
    auto root = registry_key::open_hkcu(root_subpath_.c_str());

    core::settings next{};

    next.mode = read_enum_in_range(root, vn::mode, next.mode, core::operation_mode::always_on);

    {
        auto sub = root.open_subkey(sub_transitions);
        next.transitions.arming_ms =
            read_dword(sub, vn::transitions_arming_ms, next.transitions.arming_ms);
        next.transitions.disarming_ms =
            read_dword(sub, vn::transitions_disarming_ms, next.transitions.disarming_ms);
    }

    {
        auto sub = root.open_subkey(sub_auto_detect);
        next.auto_detect.activate_delay_ms =
            read_dword(sub, vn::auto_activate_delay_ms, next.auto_detect.activate_delay_ms);
        next.auto_detect.deactivate_delay_ms =
            read_dword(sub, vn::auto_deactivate_delay_ms, next.auto_detect.deactivate_delay_ms);
        next.auto_detect.processes =
            read_multi_sz(sub, vn::auto_processes, next.auto_detect.processes);
    }

    {
        auto sub               = root.open_subkey(sub_indicator);
        next.indicator.enabled = read_bool(sub, vn::indicator_enabled, next.indicator.enabled);
    }

    {
        auto sub = root.open_subkey(sub_startup);
        next.startup.start_with_windows =
            read_bool(sub, vn::startup_start_with_windows, next.startup.start_with_windows);
    }

    settings_ = std::move(next);
    return true;
}

bool registry_settings_store::save() {
    auto root = registry_key::create_hkcu(root_subpath_.c_str());
    if (!root.valid()) {
        return false;
    }

    // Accumulate the first non-success status across all writes. A GPO lock,
    // AV quarantine or quota overrun on a single value must surface, not get
    // reported as "Settings updated".
    LSTATUS    status = ERROR_SUCCESS;
    const auto record = [&status](LSTATUS s) noexcept {
        if (status == ERROR_SUCCESS && s != ERROR_SUCCESS) {
            status = s;
        }
    };

    record(write_enum(root, vn::mode, settings_.mode));

    {
        auto sub = root.create_subkey(sub_transitions);
        if (!sub.valid()) {
            return false;
        }
        record(write_dword(sub, vn::transitions_arming_ms, settings_.transitions.arming_ms));
        record(write_dword(sub, vn::transitions_disarming_ms, settings_.transitions.disarming_ms));
    }

    {
        auto sub = root.create_subkey(sub_auto_detect);
        if (!sub.valid()) {
            return false;
        }
        record(
            write_dword(sub, vn::auto_activate_delay_ms, settings_.auto_detect.activate_delay_ms));
        record(write_dword(sub, vn::auto_deactivate_delay_ms,
                           settings_.auto_detect.deactivate_delay_ms));
        record(write_multi_sz(sub, vn::auto_processes, settings_.auto_detect.processes));
    }

    {
        auto sub = root.create_subkey(sub_indicator);
        if (!sub.valid()) {
            return false;
        }
        record(write_bool(sub, vn::indicator_enabled, settings_.indicator.enabled));
    }

    {
        auto sub = root.create_subkey(sub_startup);
        if (!sub.valid()) {
            return false;
        }
        record(
            write_bool(sub, vn::startup_start_with_windows, settings_.startup.start_with_windows));
    }

    return status == ERROR_SUCCESS;
}

bool registry_settings_store::update(const core::settings& new_settings) {
    settings_ = new_settings;
    return save();
}

} // namespace privacy_screen::win::settings
