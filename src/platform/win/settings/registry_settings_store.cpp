// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/settings/registry_settings_store.hpp"

#include "platform/win/settings/registry_helpers.hpp"

#include <new>
#include <utility>

namespace privacy_screen::win::settings {

namespace {

constexpr wchar_t sub_transitions[] = L"Transitions";
constexpr wchar_t sub_auto_detect[] = L"AutoDetect";
constexpr wchar_t sub_indicator[]   = L"Indicator";

namespace vn {
constexpr wchar_t mode[]                     = L"Mode";
constexpr wchar_t transitions_arming_ms[]    = L"ArmingMs";
constexpr wchar_t transitions_disarming_ms[] = L"DisarmingMs";
constexpr wchar_t auto_activate_delay_ms[]   = L"ActivateDelayMs";
constexpr wchar_t auto_deactivate_delay_ms[] = L"DeactivateDelayMs";
constexpr wchar_t auto_processes[]           = L"Processes";
constexpr wchar_t indicator_enabled[]        = L"Enabled";
} // namespace vn

// A delay longer than the dialog accepts is a damaged or mistyped value. The arming and disarming
// times are not in the dialog at all, so a bad one would leave privacy mode turning on or off for
// days with no way to correct it from the app.
std::uint32_t read_delay(const registry_key& key, const wchar_t* name,
                         std::uint32_t default_value) noexcept {
    const auto value = read_dword(key, name, default_value);
    return value <= core::max_delay_ms ? value : default_value;
}

} // namespace

registry_settings_store::registry_settings_store(std::wstring key)
    : key_(std::move(key)) {}

core::settings registry_settings_store::load() {
    // Read-only: on first launch nothing is created and the struct
    // defaults flow through.
    auto root = registry_key::open_hkcu(key_.c_str());

    core::settings next{};

    next.mode = read_enum_in_range(root, vn::mode, next.mode, core::operation_mode::always_on);

    {
        auto sub = root.open_subkey(sub_transitions);
        next.transitions.arming_ms =
            read_delay(sub, vn::transitions_arming_ms, next.transitions.arming_ms);
        next.transitions.disarming_ms =
            read_delay(sub, vn::transitions_disarming_ms, next.transitions.disarming_ms);
    }

    {
        auto sub = root.open_subkey(sub_auto_detect);
        next.auto_detect.activate_delay_ms =
            read_delay(sub, vn::auto_activate_delay_ms, next.auto_detect.activate_delay_ms);
        next.auto_detect.deactivate_delay_ms =
            read_delay(sub, vn::auto_deactivate_delay_ms, next.auto_detect.deactivate_delay_ms);
        next.auto_detect.processes =
            read_multi_sz(sub, vn::auto_processes, next.auto_detect.processes);
    }

    {
        auto sub               = root.open_subkey(sub_indicator);
        next.indicator.enabled = read_bool(sub, vn::indicator_enabled, next.indicator.enabled);
    }

    return next;
}

bool registry_settings_store::save(const core::settings& values) noexcept {
    auto root = registry_key::create_hkcu(key_.c_str());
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

    record(write_enum(root, vn::mode, values.mode));

    {
        auto sub = root.create_subkey(sub_transitions);
        if (!sub.valid()) {
            return false;
        }
        record(write_dword(sub, vn::transitions_arming_ms, values.transitions.arming_ms));
        record(write_dword(sub, vn::transitions_disarming_ms, values.transitions.disarming_ms));
    }

    {
        auto sub = root.create_subkey(sub_auto_detect);
        if (!sub.valid()) {
            return false;
        }
        record(write_dword(sub, vn::auto_activate_delay_ms, values.auto_detect.activate_delay_ms));
        record(
            write_dword(sub, vn::auto_deactivate_delay_ms, values.auto_detect.deactivate_delay_ms));
        try {
            record(write_multi_sz(sub, vn::auto_processes, values.auto_detect.processes));
        } catch (const std::bad_alloc&) {
            record(ERROR_NOT_ENOUGH_MEMORY);
        }
    }

    {
        auto sub = root.create_subkey(sub_indicator);
        if (!sub.valid()) {
            return false;
        }
        record(write_bool(sub, vn::indicator_enabled, values.indicator.enabled));
    }

    return status == ERROR_SUCCESS;
}

} // namespace privacy_screen::win::settings
