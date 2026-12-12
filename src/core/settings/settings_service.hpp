// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/settings.hpp"
#include "core/ports/autostart.hpp"
#include "core/ports/notifier.hpp"
#include "core/ports/settings_store.hpp"
#include "core/presentation/presenter.hpp"

#include <functional>

namespace privacy_screen::core {

/// Owns the settings: loads them once, applies each change at once, saves it and tells the user how
/// it went. Whether the app starts with Windows comes from the autostart port rather than the
/// store; the port answers later, and until it does the setting reads as off.
///
/// Main thread only. The autostart port must not answer once this object is gone.
class settings_service {
public:
    struct dependencies {
        ports::settings_store& store;
        ports::autostart&      autostart;
        ports::notifier&       notifier;
    };

    /// Receives the settings after every change.
    using change_handler = std::move_only_function<void(const settings&) noexcept>;

    settings_service(dependencies deps, change_handler on_change);

    settings_service(const settings_service&)            = delete;
    settings_service(settings_service&&)                 = delete;
    settings_service& operator=(const settings_service&) = delete;
    settings_service& operator=(settings_service&&)      = delete;
    ~settings_service()                                  = default;

    [[nodiscard]] const settings& current() const noexcept {
        return current_;
    }

    /// Asks the autostart port whether the app starts with Windows.
    void refresh_start_with_windows() noexcept;

    void toggle_auto_detect() noexcept;
    void toggle_status_badge() noexcept;

    /// Ignored while an earlier change to the setting is under way, since it would act on the state
    /// that change is leaving.
    void toggle_start_with_windows() noexcept;

    /// Applies what the user changed in the settings dialog, which opened showing `shown`. Only the
    /// fields that differ from `shown` change, so a change made elsewhere while the dialog was open
    /// stays.
    void apply_from_dialog(const settings& shown, const settings& edited) noexcept;

private:
    /// Applies `updated` and saves it. Returns false if it could not be saved.
    [[nodiscard]] bool commit(settings updated) noexcept;

    /// `announce` tells the user the outcome; a failure is reported either way.
    void request_start_with_windows(bool enabled, bool announce) noexcept;
    void mirror_start_with_windows(bool enabled) noexcept;

    void notify(presentation::notice what) noexcept;

    dependencies   deps_;
    change_handler on_change_;
    settings       current_;
    int            autostart_requests_ = 0;
};

} // namespace privacy_screen::core
