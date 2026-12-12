// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/common/message_window.hpp"

#include "support/gui_resources.hpp"

#include <windows.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

using privacy_screen::tests::support::user_object_count;

namespace {

constexpr UINT    test_message  = WM_APP + 7;
constexpr LRESULT test_response = 42;

class recording_window final : public privacy_screen::win::message_window {
public:
    recording_window() {
        created_ = create({.class_name = L"privacy_screen_message_window_test"}).has_value();
    }

    [[nodiscard]] bool created() const noexcept {
        return created_;
    }

    [[nodiscard]] bool received(UINT message) const {
        return std::ranges::find(messages_, message) != messages_.end();
    }

    WPARAM last_wparam = 0;

private:
    LRESULT handle_message(UINT message, WPARAM wparam, LPARAM lparam) noexcept override {
        messages_.push_back(message);
        if (message == test_message) {
            last_wparam = wparam;
            return test_response;
        }
        return message_window::handle_message(message, wparam, lparam);
    }

    std::vector<UINT> messages_;
    bool              created_ = false;
};

} // namespace

TEST(message_window, sees_the_messages_sent_during_creation) {
    const recording_window window;
    ASSERT_TRUE(window.created());
    EXPECT_NE(window.handle(), nullptr);
    EXPECT_TRUE(window.received(WM_NCCREATE));
    EXPECT_TRUE(window.received(WM_CREATE));
}

TEST(message_window, routes_messages_to_the_object) {
    recording_window window;
    ASSERT_TRUE(window.created());

    EXPECT_EQ(SendMessageW(window.handle(), test_message, 5, 0), test_response);
    EXPECT_EQ(window.last_wparam, 5U);
}

TEST(message_window, destroys_the_window_with_the_object) {
    HWND handle = nullptr;
    {
        const recording_window window;
        ASSERT_TRUE(window.created());
        handle = window.handle();
        ASSERT_TRUE(IsWindow(handle));
    }
    EXPECT_FALSE(IsWindow(handle));
}

TEST(message_window, lets_go_of_a_window_destroyed_elsewhere) {
    recording_window window;
    ASSERT_TRUE(window.created());

    ASSERT_TRUE(DestroyWindow(window.handle()));
    EXPECT_TRUE(window.received(WM_DESTROY));
    EXPECT_EQ(window.handle(), nullptr);
}

TEST(message_window, leaks_no_user_objects) {
    {
        // Warm-up: the first window also registers the class.
        const recording_window warm_up;
    }
    const DWORD before = user_object_count();
    for (int i = 0; i < 200; ++i) {
        const recording_window window;
        ASSERT_TRUE(window.created());
    }
    EXPECT_EQ(user_object_count(), before);
}
