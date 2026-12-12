// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/tray/tray_ui_impl.hpp"

#include <windows.h>
#include <shellapi.h>

#include <gtest/gtest.h>
#include <wil/resource.h>

#include <string>
#include <vector>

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

// Stands in for `Shell_NotifyIconW`, which takes a plain function, so its state is static.
struct fake_shell {
    static inline bool                      taskbar_up = false;
    static inline std::vector<std::wstring> balloons;

    static BOOL WINAPI notify(DWORD message, PNOTIFYICONDATAW data) {
        if (!taskbar_up) {
            return FALSE;
        }
        if (message == NIM_MODIFY && (data->uFlags & NIF_INFO) != 0) {
            balloons.emplace_back(data->szInfoTitle);
        }
        return TRUE;
    }
};

class tray_without_taskbar : public ::testing::Test {
protected:
    void SetUp() override {
        fake_shell::taskbar_up = false;
        fake_shell::balloons.clear();
        ASSERT_FALSE(tray_.install([](tray_command) {}));
    }

    tray_ui_impl tray_{nullptr, nullptr, &fake_shell::notify};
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

TEST_F(tray_without_taskbar, a_balloon_waits_for_the_icon) {
    tray_.show_balloon("Hotkey unavailable", "Another app uses it.");
    EXPECT_TRUE(fake_shell::balloons.empty());

    fake_shell::taskbar_up = true;
    ASSERT_TRUE(tray_.reinstall());
    EXPECT_EQ(fake_shell::balloons, std::vector<std::wstring>{L"Hotkey unavailable"});

    // As after a change of display scaling, when Explorer asks for the icons again.
    ASSERT_TRUE(tray_.reinstall());
    EXPECT_EQ(fake_shell::balloons.size(), 1U);
}

TEST_F(tray_without_taskbar, only_the_last_balloon_waits) {
    tray_.show_balloon("Privacy mode on", "The local display is blank.");
    tray_.show_balloon("Privacy mode off", "The local display is visible again.");

    fake_shell::taskbar_up = true;
    ASSERT_TRUE(tray_.reinstall());
    EXPECT_EQ(fake_shell::balloons, std::vector<std::wstring>{L"Privacy mode off"});
}
