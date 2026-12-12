// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/common/message_window.hpp"

#include "platform/win/common/hresult.hpp"
#include "platform/win/common/window_class.hpp"

namespace privacy_screen::win {

message_window::~message_window() {
    if (window_) {
        // The derived object is already destroyed, so the messages `DestroyWindow` sends must not
        // reach `handle_message`.
        SetWindowLongPtrW(window_.get(), GWLP_USERDATA, 0);
    }
}

std::expected<void, HRESULT> message_window::create(const creation& params) noexcept {
    const HINSTANCE instance = GetModuleHandleW(nullptr);

    WNDCLASSEXW window_class{};
    window_class.cbSize        = sizeof(window_class);
    window_class.lpfnWndProc   = &message_window::procedure;
    window_class.hInstance     = instance;
    window_class.hIcon         = params.icon;
    window_class.hIconSm       = params.icon;
    window_class.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    window_class.lpszClassName = params.class_name;
    if (auto registered = register_window_class(window_class); !registered) {
        return registered;
    }

    // `procedure` takes ownership of the handle on `WM_NCCREATE`.
    if (CreateWindowExW(params.ex_style, params.class_name, params.title, params.style, 0, 0, 0, 0,
                        nullptr, nullptr, instance, this)
        == nullptr) {
        const HRESULT error = last_error_hresult();
        // A window that failed after `WM_NCCREATE` no longer exists, whatever the handle says.
        (void)window_.release();
        return std::unexpected(error);
    }
    return {};
}

LRESULT message_window::handle_message(UINT message, WPARAM wparam, LPARAM lparam) noexcept {
    return DefWindowProcW(window_.get(), message, wparam, lparam);
}

LRESULT CALLBACK message_window::procedure(HWND window, UINT message, WPARAM wparam,
                                           LPARAM lparam) noexcept {
    if (message == WM_NCCREATE) {
        auto* const created = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        auto* const self    = static_cast<message_window*>(created->lpCreateParams);
        self->window_.reset(window);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }

    auto* const self = reinterpret_cast<message_window*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (self == nullptr) {
        return DefWindowProcW(window, message, wparam, lparam);
    }

    const LRESULT result = self->handle_message(message, wparam, lparam);
    if (message == WM_NCDESTROY) {
        // The window is gone; the object must neither use nor destroy the handle again.
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        (void)self->window_.release();
    }
    return result;
}

} // namespace privacy_screen::win
