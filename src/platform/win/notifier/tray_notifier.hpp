// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/notifier.hpp"
#include "platform/win/tray/tray_ui_impl.hpp"

namespace privacy_screen::win::notifier {

/// Shows notifications as balloons from the tray icon, so they appear only while it is installed.
class tray_notifier final : public core::ports::notifier {
public:
    explicit tray_notifier(tray::tray_ui_impl* tray);

    tray_notifier(const tray_notifier&)            = delete;
    tray_notifier(tray_notifier&&)                 = delete;
    tray_notifier& operator=(const tray_notifier&) = delete;
    tray_notifier& operator=(tray_notifier&&)      = delete;
    ~tray_notifier() override                      = default;

    void show(const core::notification& message) noexcept override;

private:
    tray::tray_ui_impl* tray_;
};

} // namespace privacy_screen::win::notifier
