// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/notifier/tray_notifier.hpp"

#include <string>

namespace privacy_screen::win::notifier {

namespace {

std::string compose_body(core::session_state new_state, std::string_view reason) {
    std::string body;
    switch (new_state) {
        case core::session_state::idle:
            body = "Local display restored";
            break;
        case core::session_state::arming:
            body = "Blackout engaging in a moment";
            break;
        case core::session_state::active:
            body = "Local display is blanked";
            break;
        case core::session_state::disarming:
            body = "Restoring local display";
            break;
    }
    if (!reason.empty()) {
        body.append(" (");
        body.append(reason);
        body.append(")");
    }
    return body;
}

std::string_view title_for(core::session_state s) {
    switch (s) {
        case core::session_state::idle:
            return "Privacy Screen - off";
        case core::session_state::arming:
            return "Privacy Screen - arming";
        case core::session_state::active:
            return "Privacy Screen - ACTIVE";
        case core::session_state::disarming:
            return "Privacy Screen - restoring";
    }
    return "Privacy Screen";
}

} // namespace

tray_notifier::tray_notifier(core::ports::tray_ui* tray)
    : tray_(tray) {}

void tray_notifier::announce_state(core::session_state new_state,
                                   std::string_view    reason) noexcept {
    if (tray_ == nullptr) {
        return;
    }
    // Skip the transient arming/disarming states; they fire on every toggle
    // and the tray tooltip already reflects them.
    if (new_state == core::session_state::arming || new_state == core::session_state::disarming) {
        return;
    }
    try {
        tray_->show_balloon(title_for(new_state), compose_body(new_state, reason));
    } catch (...) {
    }
}

void tray_notifier::announce_blank_failed() noexcept {
    announce("Privacy Screen - not blanked", "Could not blank the local display. Retrying.");
}

void tray_notifier::announce(std::string_view title, std::string_view body) noexcept {
    if (tray_ == nullptr) {
        return;
    }
    try {
        tray_->show_balloon(title, body);
    } catch (...) {
    }
}

} // namespace privacy_screen::win::notifier
