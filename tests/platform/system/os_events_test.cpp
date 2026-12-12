// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/system/os_events.hpp"

#include <windows.h>
#include <wtsapi32.h>

#include <gtest/gtest.h>
#include <wil/resource.h>

#include <optional>

using privacy_screen::core::system_event;
using privacy_screen::win::system::subscribe_to_session_changes;
using privacy_screen::win::system::translate_system_message;

TEST(os_events, session_changes_map_to_events) {
    EXPECT_EQ(translate_system_message(WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK),
              system_event::session_locked);
    EXPECT_EQ(translate_system_message(WM_WTSSESSION_CHANGE, WTS_SESSION_UNLOCK),
              system_event::session_unlocked);
    EXPECT_EQ(translate_system_message(WM_WTSSESSION_CHANGE, WTS_CONSOLE_CONNECT),
              system_event::console_connected);
    EXPECT_EQ(translate_system_message(WM_WTSSESSION_CHANGE, WTS_CONSOLE_DISCONNECT),
              system_event::console_disconnected);
    EXPECT_EQ(translate_system_message(WM_WTSSESSION_CHANGE, WTS_REMOTE_CONNECT),
              system_event::remote_connected);
    EXPECT_EQ(translate_system_message(WM_WTSSESSION_CHANGE, WTS_REMOTE_DISCONNECT),
              system_event::remote_disconnected);
}

TEST(os_events, other_session_changes_are_dropped) {
    EXPECT_EQ(translate_system_message(WM_WTSSESSION_CHANGE, WTS_SESSION_LOGON), std::nullopt);
    EXPECT_EQ(translate_system_message(WM_WTSSESSION_CHANGE, WTS_SESSION_LOGOFF), std::nullopt);
    EXPECT_EQ(translate_system_message(WM_WTSSESSION_CHANGE, WTS_SESSION_REMOTE_CONTROL),
              std::nullopt);
}

TEST(os_events, suspend_is_reported) {
    EXPECT_EQ(translate_system_message(WM_POWERBROADCAST, PBT_APMSUSPEND),
              system_event::suspending);
}

TEST(os_events, resume_is_reported_once) {
    EXPECT_EQ(translate_system_message(WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC),
              system_event::resumed);
    EXPECT_EQ(translate_system_message(WM_POWERBROADCAST, PBT_APMRESUMESUSPEND), std::nullopt);
}

TEST(os_events, other_power_broadcasts_are_dropped) {
    EXPECT_EQ(translate_system_message(WM_POWERBROADCAST, PBT_APMPOWERSTATUSCHANGE), std::nullopt);
    EXPECT_EQ(translate_system_message(WM_POWERBROADCAST, PBT_POWERSETTINGCHANGE), std::nullopt);
}

TEST(os_events, session_ending_needs_a_confirmed_end) {
    EXPECT_EQ(translate_system_message(WM_ENDSESSION, TRUE), system_event::session_ending);
    EXPECT_EQ(translate_system_message(WM_ENDSESSION, FALSE), std::nullopt);
    EXPECT_EQ(translate_system_message(WM_QUERYENDSESSION, 0), std::nullopt);
}

TEST(os_events, display_change_is_reported) {
    EXPECT_EQ(translate_system_message(WM_DISPLAYCHANGE, 32), system_event::display_changed);
}

TEST(os_events, codes_under_other_messages_are_dropped) {
    EXPECT_EQ(translate_system_message(WM_TIMER, WTS_SESSION_LOCK), std::nullopt);
    EXPECT_EQ(translate_system_message(WM_APP, PBT_APMSUSPEND), std::nullopt);
}

TEST(os_events, subscription_needs_a_window) {
    EXPECT_FALSE(subscribe_to_session_changes(nullptr).has_value());
}

TEST(os_events, subscription_holds_the_window) {
    const wil::unique_hwnd window{CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr,
                                                  nullptr, GetModuleHandleW(nullptr), nullptr)};
    ASSERT_TRUE(window);

    const auto subscription = subscribe_to_session_changes(window.get());
    ASSERT_TRUE(subscription.has_value()) << "HRESULT " << subscription.error();
    EXPECT_EQ(subscription->get(), window.get());
}
