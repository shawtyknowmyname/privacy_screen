// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

namespace privacy_screen::core {

/// What the local display should look like.
struct display_target {
    /// A capture-excluded overlay hides the desktop from the room.
    bool covered = false;

    /// The backlight is down, where the hardware lets software set it.
    bool dimmed = false;

    bool operator==(const display_target&) const = default;
};

/// What is in place after the display was brought towards a target.
struct display_report {
    bool covered = false;

    /// Remote capture sees through the overlay. Without it the remote side sees the overlay too.
    bool capture_excluded = false;

    bool operator==(const display_report&) const = default;
};

} // namespace privacy_screen::core
