// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/session_snapshot.hpp"
#include "core/domain/session_state.hpp"
#include "core/domain/settings.hpp"
#include "core/presentation/views.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

/// The texts of the tray, the notifications and the badge come from here, so wording stays
/// consistent and can be tested without a desktop. The settings dialog keeps its own, next to its
/// layout.
namespace privacy_screen::core::presentation {

/// Privacy mode as the user should understand it. Unlike the session state, it tells a display
/// that is really blank from one that could not be blanked.
enum class privacy_status : std::uint8_t {
    off         = 0,
    turning_on  = 1,
    on          = 2,
    not_blanked = 3,
    turning_off = 4,
};

[[nodiscard]] privacy_status status_of(session_state state, bool display_blanked) noexcept;

/// The tray tooltip and menu for the given status. The menu's check marks follow `current`.
[[nodiscard]] tray_view tray(privacy_status status, const session_snapshot& snapshot,
                             const settings& current);

/// The badge tells the remote side that the room cannot see the screen, so it shows only while the
/// display really is blank, and only if the user wants it.
[[nodiscard]] badge_view badge(privacy_status status, const settings& current);

/// The notification to show when the status changes from `before` to `after`, if any. Passing
/// through the short turning-on and turning-off states is not announced, and neither is stopping
/// before privacy mode was on.
[[nodiscard]] std::optional<notification> notification_for_change(privacy_status          before,
                                                                  privacy_status          after,
                                                                  const session_snapshot& snapshot);

/// Outcomes of the user's own changes that are worth a notification.
enum class notice : std::uint8_t {
    auto_detect_on            = 0,
    auto_detect_off           = 1,
    start_with_windows_on     = 2,
    start_with_windows_off    = 3,
    start_with_windows_failed = 4,
    setting_not_saved         = 5,
    settings_saved            = 6,
    settings_not_saved        = 7,
};

[[nodiscard]] notification notification_for(notice what);

/// The toggle hotkey `chord` could not be registered, usually because another app owns it.
[[nodiscard]] notification hotkey_unavailable(std::string_view chord);

/// A hotkey that was unavailable has been registered after all.
[[nodiscard]] notification hotkey_available(std::string_view chord);

} // namespace privacy_screen::core::presentation
