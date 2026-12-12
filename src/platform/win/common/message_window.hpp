// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <wil/resource.h>

#include <expected>

namespace privacy_screen::win {

/// Base for a window whose messages go to a member function instead of a free window procedure.
///
/// The window lives no longer than the object: it is destroyed with it, and if something else
/// destroys it first, `handle()` turns null. Create, use and destroy the object on one thread,
/// the one that runs its message loop.
class message_window {
public:
    message_window(const message_window&)            = delete;
    message_window(message_window&&)                 = delete;
    message_window& operator=(const message_window&) = delete;
    message_window& operator=(message_window&&)      = delete;
    virtual ~message_window();

    [[nodiscard]] HWND handle() const noexcept {
        return window_.get();
    }

protected:
    struct creation {
        const wchar_t* class_name = nullptr;
        const wchar_t* title      = L"";
        DWORD          style      = WS_POPUP;
        DWORD          ex_style   = 0;
        HICON          icon       = nullptr;
    };

    message_window() = default;

    /// Registers the window class on first use and creates the window. `handle_message` already
    /// receives the messages sent while the window is being created, so call this from the
    /// derived constructor body or later, never from a base.
    [[nodiscard]] std::expected<void, HRESULT> create(const creation& params) noexcept;

    /// Handles one message. Overrides pass what they do not handle to this implementation, which
    /// calls `DefWindowProcW`.
    virtual LRESULT handle_message(UINT message, WPARAM wparam, LPARAM lparam) noexcept;

private:
    static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wparam,
                                      LPARAM lparam) noexcept;

    wil::unique_hwnd window_;
};

} // namespace privacy_screen::win
