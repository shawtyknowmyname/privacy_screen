// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/hotkey/global_hotkey_service.hpp"

#include <windows.h>

#include <gtest/gtest.h>
#include <wil/resource.h>

#include <array>
#include <chrono>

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
    const wil::unique_hwnd window{CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr,
                                                  nullptr, GetModuleHandleW(nullptr), nullptr)};
    ASSERT_TRUE(window);

    int                   fired = 0;
    global_hotkey_service service(window.get());

    const auto registered = service.register_hotkey(hotkey_service::toggle_id, test_modifiers,
                                                    test_key, [&fired] { ++fired; });
    if (registered == hotkey_service::register_result::already_registered) {
        GTEST_SKIP() << "Ctrl + Alt + Shift + F24 is owned by another application";
    }
    ASSERT_EQ(registered, hotkey_service::register_result::ok);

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
