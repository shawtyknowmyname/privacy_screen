// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/indicator/status_badge_overlay.hpp"

#include "support/gui_resources.hpp"

#include <windows.h>

#include <gtest/gtest.h>

using privacy_screen::core::session_state;
using privacy_screen::tests::support::gdi_object_count;
using privacy_screen::tests::support::user_object_count;
using privacy_screen::win::indicator::status_badge_overlay;

namespace {

HWND find_badge() noexcept {
    return FindWindowW(L"privacy_screen_status_badge", nullptr);
}

} // namespace

TEST(status_badge_overlay, shows_only_while_active) {
    status_badge_overlay badge;

    badge.show(session_state::arming);
    EXPECT_EQ(find_badge(), nullptr);

    badge.show(session_state::active);
    EXPECT_NE(find_badge(), nullptr);

    badge.hide();
    EXPECT_EQ(find_badge(), nullptr);
}

TEST(status_badge_overlay, disabling_removes_a_shown_badge) {
    status_badge_overlay badge;
    badge.show(session_state::active);
    ASSERT_NE(find_badge(), nullptr);

    badge.set_enabled(false);
    EXPECT_EQ(find_badge(), nullptr);

    badge.show(session_state::active);
    EXPECT_EQ(find_badge(), nullptr);
}

TEST(status_badge_overlay, show_hide_cycles_keep_object_counts_flat) {
    status_badge_overlay badge;
    badge.show(session_state::active);
    badge.hide();

    const DWORD users = user_object_count();
    const DWORD gdi   = gdi_object_count();
    for (int i = 0; i < 100; ++i) {
        badge.show(session_state::active);
        badge.hide();
    }
    EXPECT_EQ(user_object_count(), users);
    EXPECT_EQ(gdi_object_count(), gdi);
}

TEST(status_badge_overlay, repainting_keeps_gdi_object_count_flat) {
    status_badge_overlay badge;
    badge.show(session_state::active);
    const HWND window = find_badge();
    ASSERT_NE(window, nullptr);
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);

    const DWORD gdi = gdi_object_count();
    for (int i = 0; i < 100; ++i) {
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    }
    EXPECT_EQ(gdi_object_count(), gdi);
}
