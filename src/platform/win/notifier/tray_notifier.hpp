// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/notifier/notifier.hpp"
#include "platform/win/tray/tray_ui.hpp"

namespace privacy_screen::win::notifier {

/// Notifier that delegates toasts to the shared `tray_ui::show_balloon`.
class tray_notifier final : public notifier {
public:
    explicit tray_notifier(tray::tray_ui* tray);

    tray_notifier(const tray_notifier&)            = delete;
    tray_notifier(tray_notifier&&)                 = delete;
    tray_notifier& operator=(const tray_notifier&) = delete;
    tray_notifier& operator=(tray_notifier&&)      = delete;

    void announce_state(core::session_state new_state,
                        std::string_view    reason) noexcept override;

    void announce_blank_failed() noexcept override;

    void announce(std::string_view title,
                  std::string_view body) noexcept override;

private:
    tray::tray_ui* tray_;
};

} // namespace privacy_screen::win::notifier
