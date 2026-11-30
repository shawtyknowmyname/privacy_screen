// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace privacy_screen::infra::config {

/// Operating mode. manual: hotkey/tray only. auto_remote: follows the
/// detector with debounce. always_on: active until the user releases.
enum class operation_mode : std::uint8_t {
    manual      = 0,
    auto_remote = 1,
    always_on   = 2,
};

/// Entire user-visible configuration surface.
struct settings {
    operation_mode mode = operation_mode::auto_remote;

    struct auto_detect {
        std::uint32_t activate_delay_ms   = 1500;
        std::uint32_t deactivate_delay_ms = 1500;

        // Only session-scoped process names; always-running host services
        // belong on their own dedicated detectors instead.
        std::vector<std::string> processes = {
            "remoting_desktop.exe",
            "parsecd.exe",
            "MeshAgent.exe",
            "winvnc.exe",
        };
    } auto_detect;

    /// Duration of the arming/disarming animation windows; independent of
    /// the auto-detect debounce.
    struct transition_settings {
        std::uint32_t arming_ms    = 300;
        std::uint32_t disarming_ms = 300;
    } transitions;

    struct indicator_settings {
        bool enabled = true;
    } indicator;

    struct startup_settings {
        bool start_with_windows = false;
    } startup;
};

/// Persists `settings`. Main-thread only.
class config_store {
public:
    config_store()                               = default;
    config_store(const config_store&)            = delete;
    config_store(config_store&&)                 = delete;
    config_store& operator=(const config_store&) = delete;
    config_store& operator=(config_store&&)      = delete;
    virtual ~config_store()                      = default;

    virtual bool load() = 0;
    virtual bool save() = 0;

    [[nodiscard]] virtual const settings& current() const noexcept = 0;

    /// Replaces settings and persists; returns false on persistence failure
    /// (the in-memory snapshot is updated regardless).
    virtual bool update(const settings& new_settings) = 0;
};

} // namespace privacy_screen::infra::config
