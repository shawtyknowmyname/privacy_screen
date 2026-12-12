// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/presentation/views.hpp"

namespace privacy_screen::core::ports {

/// Badge that tells the remote operator privacy mode is on. Remote capture sees it; the local user
/// does not, because the overlay covers it.
class status_indicator {
public:
    status_indicator()                                   = default;
    status_indicator(const status_indicator&)            = delete;
    status_indicator(status_indicator&&)                 = delete;
    status_indicator& operator=(const status_indicator&) = delete;
    status_indicator& operator=(status_indicator&&)      = delete;
    virtual ~status_indicator()                          = default;

    /// Shows, moves or hides the badge to match `view`. Meant to be called on every tick, so that
    /// a badge that could not be created is retried and one on a resized display is moved.
    virtual void reconcile(const badge_view& view) noexcept = 0;
};

} // namespace privacy_screen::core::ports
