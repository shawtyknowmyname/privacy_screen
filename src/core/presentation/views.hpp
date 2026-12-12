// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace privacy_screen::core {

/// A short message shown to the local user next to the tray icon.
struct notification {
    std::string title;
    std::string body;

    bool operator==(const notification&) const = default;
};

/// What a tray menu item does when chosen.
enum class tray_command : std::uint8_t {
    toggle_privacy_mode       = 0,
    toggle_auto_detect        = 1,
    toggle_status_badge       = 2,
    toggle_start_with_windows = 3,
    open_settings             = 4,
    show_about                = 5,
    quit                      = 6,
};

inline constexpr std::size_t tray_command_count = 7;

/// One line of the tray menu. An item without a command is a separator. `&` in the label marks the
/// access key.
struct menu_item {
    std::optional<tray_command> command;
    std::string                 label;
    bool                        checked = false;

    bool operator==(const menu_item&) const = default;
};

/// Everything the tray icon shows.
struct tray_view {
    std::string            tooltip;
    std::vector<menu_item> menu;

    bool operator==(const tray_view&) const = default;
};

/// The badge the remote side sees on the shared screen.
struct badge_view {
    bool        visible = false;
    std::string text;

    bool operator==(const badge_view&) const = default;
};

} // namespace privacy_screen::core
