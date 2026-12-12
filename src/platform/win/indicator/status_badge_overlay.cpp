// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/indicator/status_badge_overlay.hpp"

#include "platform/win/common/unicode.hpp"
#include "platform/win/common/window_class.hpp"

#include <utility>

namespace privacy_screen::win::indicator {

namespace {

constexpr wchar_t class_name[] = L"privacy_screen_status_badge";

constexpr int width_px  = 260;
constexpr int height_px = 44;
constexpr int margin_px = 20;

// Muted white label with a small green status dot: only visible in the
// composited capture frame since the main overlay covers everything locally.
constexpr COLORREF badge_text_color  = RGB(0xFF, 0xFF, 0xFF);
constexpr COLORREF badge_text_shadow = RGB(0x1E, 0x1E, 0x1E);
constexpr COLORREF badge_dot_color   = RGB(0x25, 0xE0, 0x8A);
constexpr COLORREF badge_colorkey    = RGB(0x00, 0x00, 0x00);
constexpr BYTE     badge_alpha       = 135; // ~53 % opacity on content

constexpr int badge_dot_size_px = 10;
constexpr int badge_dot_gap_px  = 10;

// Longer text would not fit the badge anyway.
constexpr int max_text_length = 64;

wil::unique_hfont create_label_font() noexcept {
    LOGFONTW lf{};
    lf.lfHeight         = -16;
    lf.lfWeight         = FW_SEMIBOLD;
    lf.lfCharSet        = DEFAULT_CHARSET;
    lf.lfOutPrecision   = OUT_DEFAULT_PRECIS;
    lf.lfClipPrecision  = CLIP_DEFAULT_PRECIS;
    lf.lfQuality        = CLEARTYPE_QUALITY;
    lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
    lstrcpyW(lf.lfFaceName, L"Segoe UI");
    return wil::unique_hfont{CreateFontIndirectW(&lf)};
}

void paint_badge(HWND window) noexcept {
    PAINTSTRUCT ps{};
    const auto  paint_dc = wil::BeginPaint(window, &ps);
    if (!paint_dc) {
        return;
    }

    wchar_t   text[max_text_length]{};
    const int length = GetWindowTextW(window, text, max_text_length);

    RECT rc{};
    GetClientRect(window, &rc);
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;

    // Declared in this order so that each object is deselected before it is deleted.
    const wil::unique_hdc     memory_dc{CreateCompatibleDC(paint_dc.get())};
    const wil::unique_hbitmap bitmap{CreateCompatibleBitmap(paint_dc.get(), w, h)};
    if (!memory_dc || !bitmap) {
        return;
    }
    const auto bitmap_selection = wil::SelectObject(memory_dc.get(), bitmap.get());

    // Color-key fill: every non-text pixel becomes fully transparent.
    const RECT full = {0, 0, w, h};
    {
        const wil::unique_hbrush key{CreateSolidBrush(badge_colorkey)};
        FillRect(memory_dc.get(), &full, key.get());
    }

    const wil::unique_hfont font           = create_label_font();
    const auto              font_selection = wil::SelectObject(memory_dc.get(), font.get());
    SetBkMode(memory_dc.get(), TRANSPARENT);

    // Center the whole dot+gap+text group as one unit.
    SIZE text_size{};
    GetTextExtentPoint32W(memory_dc.get(), text, length, &text_size);
    const int group_w  = badge_dot_size_px + badge_dot_gap_px + text_size.cx;
    const int start_x  = (w - group_w) / 2;
    const int center_y = h / 2;

    {
        // Matching pen + brush gives the circle a flat color edge.
        const wil::unique_hbrush dot_brush{CreateSolidBrush(badge_dot_color)};
        const wil::unique_hpen   dot_pen{CreatePen(PS_SOLID, 1, badge_dot_color)};
        const auto brush_selection = wil::SelectObject(memory_dc.get(), dot_brush.get());
        const auto pen_selection   = wil::SelectObject(memory_dc.get(), dot_pen.get());
        Ellipse(memory_dc.get(), start_x, center_y - badge_dot_size_px / 2,
                start_x + badge_dot_size_px, center_y + badge_dot_size_px / 2);
    }

    // Soft shadow + crisp white label, aligned after the dot.
    const int text_x  = start_x + badge_dot_size_px + badge_dot_gap_px;
    RECT      text_rc = {text_x, 0, w, h};

    OffsetRect(&text_rc, 0, 1);
    SetTextColor(memory_dc.get(), badge_text_shadow);
    DrawTextW(memory_dc.get(), text, length, &text_rc,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    OffsetRect(&text_rc, 0, -1);
    SetTextColor(memory_dc.get(), badge_text_color);
    DrawTextW(memory_dc.get(), text, length, &text_rc,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    BitBlt(paint_dc.get(), 0, 0, w, h, memory_dc.get(), 0, 0, SRCCOPY);
}

LRESULT CALLBACK badge_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_PAINT:
            paint_badge(window);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_CLOSE:
            return 0;
        default:
            break;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

bool register_badge_class() noexcept {
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = &badge_procedure;
    wc.hInstance     = GetModuleHandleW(nullptr);
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = class_name;
    return register_window_class(wc).has_value();
}

} // namespace

status_badge_overlay::status_badge_overlay(std::function<HWND()> overlay_window)
    : overlay_window_(std::move(overlay_window)) {}

void status_badge_overlay::reconcile(const core::badge_view& view) noexcept {
    if (!view.visible) {
        destroy_badge();
        return;
    }
    // Creation fails while the process is out of USER objects; retrying on every call shows the
    // badge as soon as it can be created.
    if (!window_ && !create_badge(view.text)) {
        return;
    }
    if (view.text != text_) {
        set_text(view.text);
    }
    place();
}

bool status_badge_overlay::create_badge(const std::string& text) noexcept {
    if (!register_badge_class()) {
        return false;
    }
    window_.reset(CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW
                                      | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                                  class_name, utf8_to_wide(text).c_str(), WS_POPUP, 0, 0, width_px,
                                  height_px, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr));
    if (!window_) {
        return false;
    }
    text_ = text;

    // Color-key the background and uniform-alpha everything else.
    SetLayeredWindowAttributes(window_.get(), badge_colorkey, badge_alpha,
                               LWA_COLORKEY | LWA_ALPHA);
    return true;
}

void status_badge_overlay::destroy_badge() noexcept {
    window_.reset();
    text_.clear();
    placed_ = {};
}

void status_badge_overlay::set_text(const std::string& text) noexcept {
    if (SetWindowTextW(window_.get(), utf8_to_wide(text).c_str()) == FALSE) {
        return;
    }
    text_ = text;
    InvalidateRect(window_.get(), nullptr, FALSE);
}

void status_badge_overlay::place() noexcept {
    // Top centre of the primary monitor: the familiar "you are being recorded" slot used by Zoom,
    // Teams and Meet. Checked on every call, so the badge follows a resolution change.
    const int  x = (GetSystemMetrics(SM_CXSCREEN) - width_px) / 2;
    const RECT bounds{x, margin_px, x + width_px, margin_px + height_px};
    if (EqualRect(&bounds, &placed_) != FALSE) {
        return;
    }
    // The badge and the overlay are both topmost windows of this process and share the UIAccess
    // band. On top of it, the badge would show locally until the overlay is raised again.
    const HWND overlay      = overlay_window_();
    const HWND insert_after = overlay != nullptr ? overlay : HWND_TOPMOST;
    if (SetWindowPos(window_.get(), insert_after, bounds.left, bounds.top, width_px, height_px,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW)
        != FALSE) {
        placed_ = bounds;
    }
}

} // namespace privacy_screen::win::indicator
