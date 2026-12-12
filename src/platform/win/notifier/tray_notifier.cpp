// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/notifier/tray_notifier.hpp"

namespace privacy_screen::win::notifier {

tray_notifier::tray_notifier(tray::tray_ui_impl* tray)
    : tray_(tray) {}

void tray_notifier::show(const core::notification& message) noexcept {
    if (tray_ != nullptr) {
        tray_->show_balloon(message.title, message.body);
    }
}

} // namespace privacy_screen::win::notifier
