// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/session_state.hpp"

namespace privacy_screen::win::indicator {

/// Topmost layered badge that signals privacy mode to the remote operator.
/// Included in the DWM framebuffer served to capture APIs; local user cannot
/// see it because the blackout overlay sits on top. Optional; `show()` is a
/// no-op when disabled.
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

    virtual void show(core::session_state s) noexcept = 0;
    virtual void hide() noexcept                      = 0;
};

} // namespace privacy_screen::win::indicator
