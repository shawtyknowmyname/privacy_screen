// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/session_state.hpp"

namespace privacy_screen::core::ports {

/// Badge that tells the remote operator privacy mode is on. Remote capture
/// sees it; the local user does not, because the blackout covers it.
/// Optional: `show()` does nothing while the badge is disabled.
class status_indicator {
public:
    status_indicator()                                   = default;
    status_indicator(const status_indicator&)            = delete;
    status_indicator(status_indicator&&)                 = delete;
    status_indicator& operator=(const status_indicator&) = delete;
    status_indicator& operator=(status_indicator&&)      = delete;
    virtual ~status_indicator()                          = default;

    virtual void               set_enabled(bool enabled) noexcept = 0;
    [[nodiscard]] virtual bool is_enabled() const noexcept        = 0;

    virtual void show(session_state s) noexcept = 0;
    virtual void hide() noexcept                = 0;
};

} // namespace privacy_screen::core::ports
