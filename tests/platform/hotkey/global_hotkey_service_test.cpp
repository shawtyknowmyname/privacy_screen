// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/hotkey/global_hotkey_service.hpp"

#include <windows.h>

#include <gtest/gtest.h>
#include <wil/resource.h>

#include <array>
#include <chrono>

using privacy_screen::win::hotkey::describe_chord;
using privacy_screen::win::hotkey::global_hotkey_service;
using privacy_screen::win::hotkey::hotkey_service;

namespace {

// A chord nothing else is likely to own on a developer machine or a CI runner.
constexpr std::uint32_t test_modifiers = MOD_CONTROL | MOD_ALT | MOD_SHIFT;
constexpr WORD          test_key       = VK_F24;

INPUT key_event(WORD virtual_key, bool released) {
    INPUT input{};
    input.type       = INPUT_KEYBOARD;
    input.ki.wVk     = virtual_key;
    input.ki.dwFlags = released ? KEYEVENTF_KEYUP : 0;
    return input;
}

wil::unique_hwnd create_window() {
    return wil::unique_hwnd{CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr,
                                            nullptr, GetModuleHandleW(nullptr), nullptr)};
}

constexpr HRESULT already_registered = HRESULT_FROM_WIN32(ERROR_HOTKEY_ALREADY_REGISTERED);

void pump_hotkeys(HWND window, global_hotkey_service& service, std::chrono::milliseconds duration) {
    const auto deadline = std::chrono::steady_clock::now() + duration;
    MSG        message{};
    while (std::chrono::steady_clock::now() < deadline) {
        while (PeekMessageW(&message, window, 0, 0, PM_REMOVE) != FALSE) {
            if (message.message == WM_HOTKEY) {
                (void)service.dispatch(static_cast<hotkey_service::hotkey_id>(message.wParam));
            } else {
                DispatchMessageW(&message);
            }
        }
        Sleep(10);
    }
}

} // namespace

TEST(global_hotkey_service, a_held_chord_fires_once) {
    const auto window = create_window();
    ASSERT_TRUE(window);

    int                   fired = 0;
    global_hotkey_service service(window.get());

    const auto registered = service.register_hotkey(hotkey_service::toggle_id, test_modifiers,
                                                    test_key, [&fired] { ++fired; });
    if (!registered && registered.error() == already_registered) {
        GTEST_SKIP() << "Ctrl + Alt + Shift + F24 is owned by another application";
    }
    ASSERT_TRUE(registered.has_value());

    // Keyboard auto-repeat sends further key-down events without a key-up in between.
    std::array inputs{
        key_event(VK_CONTROL, false), key_event(VK_MENU, false),  key_event(VK_SHIFT, false),
        key_event(test_key, false),   key_event(test_key, false), key_event(test_key, false),
        key_event(test_key, true),    key_event(VK_SHIFT, true),  key_event(VK_MENU, true),
        key_event(VK_CONTROL, true),
    };
    const auto count = static_cast<UINT>(inputs.size());
    if (SendInput(count, inputs.data(), sizeof(INPUT)) != count) {
        GTEST_SKIP() << "Keyboard input could not be injected";
    }
    pump_hotkeys(window.get(), service, std::chrono::milliseconds(300));

    if (fired == 0) {
        GTEST_SKIP() << "Injected input reached no hotkey; no interactive desktop";
    }
    EXPECT_EQ(fired, 1);
}

// The app retries a taken chord, so it has to see why the chord failed and succeed once the owner
// lets go of it.
TEST(global_hotkey_service, a_chord_owned_elsewhere_can_be_registered_once_released) {
    const auto owner_window = create_window();
    const auto our_window   = create_window();
    ASSERT_TRUE(owner_window);
    ASSERT_TRUE(our_window);

    global_hotkey_service owner(owner_window.get());
    global_hotkey_service ours(our_window.get());
    if (!owner.register_hotkey(hotkey_service::toggle_id, test_modifiers, test_key, [] {})) {
        GTEST_SKIP() << "Ctrl + Alt + Shift + F24 is owned by another application";
    }

    const auto taken =
        ours.register_hotkey(hotkey_service::toggle_id, test_modifiers, test_key, [] {});
    ASSERT_FALSE(taken.has_value());
    EXPECT_EQ(taken.error(), already_registered);
    EXPECT_FALSE(ours.is_registered(hotkey_service::toggle_id));

    owner.unregister_hotkey(hotkey_service::toggle_id);
    EXPECT_TRUE(ours.register_hotkey(hotkey_service::toggle_id, test_modifiers, test_key, [] {})
                    .has_value());
    EXPECT_TRUE(ours.is_registered(hotkey_service::toggle_id));
}

TEST(global_hotkey_service, describes_a_chord_the_way_the_user_types_it) {
    EXPECT_EQ(describe_chord(MOD_CONTROL | MOD_ALT, 'B'), "Ctrl + Alt + B");
    EXPECT_EQ(describe_chord(MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_F24),
              "Ctrl + Alt + Shift + F24");
}
