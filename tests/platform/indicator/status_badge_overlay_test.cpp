// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/indicator/status_badge_overlay.hpp"

#include "support/gui_resources.hpp"

#include <windows.h>

#include <gtest/gtest.h>
#include <wil/resource.h>

#include <string>

using privacy_screen::core::badge_view;
using privacy_screen::tests::support::gdi_object_count;
using privacy_screen::tests::support::user_object_count;
using privacy_screen::tests::support::user_object_hog;
using privacy_screen::win::indicator::status_badge_overlay;

namespace {

const badge_view shown{.visible = true, .text = "PRIVACY MODE ON"};
const badge_view hidden{};

// A running Privacy Screen has a badge with the same class, so only this process's one counts.
HWND find_badge() noexcept {
    HWND window = nullptr;
    while ((window = FindWindowExW(nullptr, window, L"privacy_screen_status_badge", nullptr))
           != nullptr) {
        DWORD owner = 0;
        GetWindowThreadProcessId(window, &owner);
        if (owner == GetCurrentProcessId()) {
            return window;
        }
    }
    return nullptr;
}

std::wstring title_of(HWND window) {
    wchar_t text[64]{};
    GetWindowTextW(window, text, 64);
    return text;
}

HWND no_overlay() noexcept {
    return nullptr;
}

} // namespace

TEST(status_badge_overlay, shows_only_while_visible) {
    status_badge_overlay badge{no_overlay};

    badge.reconcile(hidden);
    EXPECT_EQ(find_badge(), nullptr);

    badge.reconcile(shown);
    EXPECT_NE(find_badge(), nullptr);

    badge.reconcile(hidden);
    EXPECT_EQ(find_badge(), nullptr);
}

// Locally the overlay hides the badge only from above, so the badge must not land on top of it.
TEST(status_badge_overlay, appears_right_under_the_overlay) {
    const wil::unique_hwnd overlay{
        CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC",
                        L"status_badge_overlay_test", WS_POPUP, -32000, -32000, 10, 10, nullptr,
                        nullptr, GetModuleHandleW(nullptr), nullptr)};
    ASSERT_TRUE(overlay);
    ShowWindow(overlay.get(), SW_SHOWNOACTIVATE);

    status_badge_overlay badge([&overlay] { return overlay.get(); });
    badge.reconcile(shown);
    ASSERT_NE(find_badge(), nullptr);
    EXPECT_EQ(GetWindow(overlay.get(), GW_HWNDNEXT), find_badge());

    badge.reconcile(hidden);
}

// The paint handler draws the window title, so the title is what the remote side reads.
TEST(status_badge_overlay, shows_the_text_of_the_view) {
    status_badge_overlay badge{no_overlay};
    badge.reconcile(shown);
    ASSERT_NE(find_badge(), nullptr);
    EXPECT_EQ(title_of(find_badge()), L"PRIVACY MODE ON");

    badge.reconcile({.visible = true, .text = "PRIVACY MODE"});
    EXPECT_EQ(title_of(find_badge()), L"PRIVACY MODE");

    badge.reconcile(hidden);
}

TEST(status_badge_overlay, appears_once_it_can_be_created) {
    status_badge_overlay badge{no_overlay};
    {
        const user_object_hog hog;
        if (!hog.exhausted()) {
            GTEST_SKIP() << "USER object creation never failed";
        }
        badge.reconcile(shown);
        EXPECT_EQ(find_badge(), nullptr);
    }

    badge.reconcile(shown);
    EXPECT_NE(find_badge(), nullptr);

    badge.reconcile(hidden);
}

TEST(status_badge_overlay, show_hide_cycles_keep_object_counts_flat) {
    status_badge_overlay badge{no_overlay};
    badge.reconcile(shown);
    badge.reconcile(hidden);

    const DWORD users = user_object_count();
    const DWORD gdi   = gdi_object_count();
    for (int i = 0; i < 100; ++i) {
        badge.reconcile(shown);
        badge.reconcile(hidden);
    }
    EXPECT_EQ(user_object_count(), users);
    EXPECT_EQ(gdi_object_count(), gdi);
}

// `reconcile` runs on every tick while privacy mode is on.
TEST(status_badge_overlay, reconciling_again_keeps_object_counts_flat) {
    status_badge_overlay badge{no_overlay};
    badge.reconcile(shown);

    const DWORD users = user_object_count();
    const DWORD gdi   = gdi_object_count();
    for (int i = 0; i < 200; ++i) {
        badge.reconcile(shown);
    }
    EXPECT_EQ(user_object_count(), users);
    EXPECT_EQ(gdi_object_count(), gdi);

    badge.reconcile(hidden);
}

TEST(status_badge_overlay, repainting_keeps_gdi_object_count_flat) {
    status_badge_overlay badge{no_overlay};
    badge.reconcile(shown);
    const HWND window = find_badge();
    ASSERT_NE(window, nullptr);
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);

    const DWORD gdi = gdi_object_count();
    for (int i = 0; i < 100; ++i) {
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    }
    EXPECT_EQ(gdi_object_count(), gdi);

    badge.reconcile(hidden);
}
