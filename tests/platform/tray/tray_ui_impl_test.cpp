// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/tray/tray_ui_impl.hpp"

#include <windows.h>
#include <shellapi.h>

#include <gtest/gtest.h>
#include <wil/resource.h>

using privacy_screen::core::tray_command;
using privacy_screen::win::tray::tray_ui_impl;

namespace {

bool icon_shown(HWND owner) noexcept {
    NOTIFYICONIDENTIFIER icon{.cbSize = sizeof(icon), .hWnd = owner, .uID = tray_ui_impl::tray_uid};
    RECT                 where{};
    return SUCCEEDED(Shell_NotifyIconGetRect(&icon, &where));
}

class tray_ui_impl_test : public ::testing::Test {
protected:
    void SetUp() override {
        owner_.reset(CreateWindowExW(0, L"STATIC", L"tray_ui_impl_test", WS_POPUP, 0, 0, 0, 0,
                                     nullptr, nullptr, GetModuleHandleW(nullptr), nullptr));
        ASSERT_TRUE(owner_);
    }

    wil::unique_hwnd owner_;
    HICON            icon_ = LoadIconW(nullptr, IDI_APPLICATION);
};

} // namespace

TEST_F(tray_ui_impl_test, keeps_an_icon_that_explorer_kept) {
    tray_ui_impl tray(owner_.get(), icon_);
    if (!tray.install([](tray_command) {})) {
        GTEST_SKIP() << "no taskbar to add an icon to";
    }

    // What Explorer's "TaskbarCreated" leads to when the icons survived, as after a change of
    // display scaling.
    EXPECT_TRUE(tray.reinstall());
    EXPECT_TRUE(tray.is_installed());
    ASSERT_TRUE(icon_shown(owner_.get()));

    // Removal is skipped for an icon the tray takes for missing, which would leave it behind.
    tray.remove();
    EXPECT_FALSE(icon_shown(owner_.get()));
}
