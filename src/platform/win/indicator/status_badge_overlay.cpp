// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/indicator/status_badge_overlay.hpp"

namespace privacy_screen::win::indicator {

namespace {

// Muted white label with a small green status dot: only visible in the
// composited capture frame since the main overlay covers everything locally.
constexpr COLORREF badge_text_color  = RGB(0xFF, 0xFF, 0xFF);
constexpr COLORREF badge_text_shadow = RGB(0x1E, 0x1E, 0x1E);
constexpr COLORREF badge_dot_color   = RGB(0x25, 0xE0, 0x8A);
constexpr COLORREF badge_colorkey    = RGB(0x00, 0x00, 0x00);
constexpr BYTE     badge_alpha       = 135;  // ~53 % opacity on content

constexpr wchar_t badge_text[]      = L"PRIVACY SCREEN ACTIVE";
constexpr int     badge_dot_size_px = 10;
constexpr int     badge_dot_gap_px  = 10;

} // namespace

LRESULT CALLBACK status_badge_overlay::wnd_proc(HWND hwnd, UINT msg,
                                                WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            if (hdc == nullptr) {
                return 0;
            }

            RECT rc{};
            GetClientRect(hwnd, &rc);
            const int w = rc.right - rc.left;
            const int h = rc.bottom - rc.top;

            HDC     mem_dc  = CreateCompatibleDC(hdc);
            HBITMAP bmp     = CreateCompatibleBitmap(hdc, w, h);
            HGDIOBJ old_bmp = SelectObject(mem_dc, bmp);

            // Color-key fill: every non-text pixel becomes fully transparent.
            RECT   full = {0, 0, w, h};
            HBRUSH key  = CreateSolidBrush(badge_colorkey);
            FillRect(mem_dc, &full, key);
            DeleteObject(key);

            LOGFONTW lf{};
            lf.lfHeight         = -16;
            lf.lfWeight         = FW_SEMIBOLD;
            lf.lfCharSet        = DEFAULT_CHARSET;
            lf.lfOutPrecision   = OUT_DEFAULT_PRECIS;
            lf.lfClipPrecision  = CLIP_DEFAULT_PRECIS;
            lf.lfQuality        = CLEARTYPE_QUALITY;
            lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
            lstrcpyW(lf.lfFaceName, L"Segoe UI");

            HFONT   font     = CreateFontIndirectW(&lf);
            HGDIOBJ old_font = SelectObject(mem_dc, font);
            SetBkMode(mem_dc, TRANSPARENT);

            // Center the whole dot+gap+text group as one unit.
            SIZE text_size{};
            GetTextExtentPoint32W(mem_dc, badge_text,
                                  static_cast<int>(wcslen(badge_text)), &text_size);
            const int group_w = badge_dot_size_px + badge_dot_gap_px + text_size.cx;
            const int start_x = (w - group_w) / 2;
            const int center_y = h / 2;

            // Matching pen + brush gives the circle a flat color edge.
            HBRUSH dot_brush  = CreateSolidBrush(badge_dot_color);
            HPEN   dot_pen    = CreatePen(PS_SOLID, 1, badge_dot_color);
            HGDIOBJ old_brush = SelectObject(mem_dc, dot_brush);
            HGDIOBJ old_pen   = SelectObject(mem_dc, dot_pen);
            Ellipse(mem_dc,
                    start_x,
                    center_y - badge_dot_size_px / 2,
                    start_x + badge_dot_size_px,
                    center_y + badge_dot_size_px / 2);
            SelectObject(mem_dc, old_brush);
            SelectObject(mem_dc, old_pen);
            DeleteObject(dot_brush);
            DeleteObject(dot_pen);

            // Soft shadow + crisp white label, aligned after the dot.
            const int text_x = start_x + badge_dot_size_px + badge_dot_gap_px;
            RECT text_rc = {text_x, 0, w, h};

            OffsetRect(&text_rc, 0, 1);
            SetTextColor(mem_dc, badge_text_shadow);
            DrawTextW(mem_dc, badge_text, -1, &text_rc,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

            OffsetRect(&text_rc, 0, -1);
            SetTextColor(mem_dc, badge_text_color);
            DrawTextW(mem_dc, badge_text, -1, &text_rc,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

            SelectObject(mem_dc, old_font);
            DeleteObject(font);

            BitBlt(hdc, 0, 0, w, h, mem_dc, 0, 0, SRCCOPY);

            SelectObject(mem_dc, old_bmp);
            DeleteObject(bmp);
            DeleteDC(mem_dc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_CLOSE:
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

status_badge_overlay::status_badge_overlay() = default;

status_badge_overlay::~status_badge_overlay() {
    destroy_badge();
}

bool status_badge_overlay::ensure_class_registered() noexcept {
    if (class_registered_) {
        return true;
    }
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = &status_badge_overlay::wnd_proc;
    wc.hInstance     = GetModuleHandleW(nullptr);
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = class_name_;

    const ATOM atom = RegisterClassExW(&wc);
    if (atom == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }
    class_registered_ = true;
    return true;
}

void status_badge_overlay::position_at_top_center() noexcept {
    if (overlay_ == nullptr) {
        return;
    }
    // Top-center of the primary monitor: the familiar "you are being
    // recorded" slot used by Zoom / Teams / Meet.
    const int screen_w = GetSystemMetrics(SM_CXSCREEN);
    const int x = (screen_w - width_px_) / 2;
    const int y = margin_px_;
    SetWindowPos(overlay_,
                 HWND_TOPMOST,
                 x, y, width_px_, height_px_,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

bool status_badge_overlay::create_badge() noexcept {
    if (!ensure_class_registered()) {
        return false;
    }
    overlay_ = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW
            | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
        class_name_,
        L"privacy_screen_status",
        WS_POPUP,
        0, 0, width_px_, height_px_,
        nullptr,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr);
    if (overlay_ == nullptr) {
        return false;
    }

    // Color-key the background and uniform-alpha everything else.
    SetLayeredWindowAttributes(overlay_,
                               badge_colorkey,
                               badge_alpha,
                               LWA_COLORKEY | LWA_ALPHA);

    position_at_top_center();
    ShowWindow(overlay_, SW_SHOWNOACTIVATE);
    return true;
}

void status_badge_overlay::destroy_badge() noexcept {
    if (overlay_ != nullptr) {
        DestroyWindow(overlay_);
        overlay_ = nullptr;
    }
    shown_ = false;
}

void status_badge_overlay::set_enabled(bool enabled) noexcept {
    enabled_ = enabled;
    if (!enabled_ && shown_) {
        hide();
    }
}

bool status_badge_overlay::is_enabled() const noexcept {
    return enabled_;
}

void status_badge_overlay::show(core::session_state s) noexcept {
    if (!enabled_) {
        return;
    }
    if (s != core::session_state::active) {
        hide();
        return;
    }
    if (shown_ && overlay_ != nullptr) {
        position_at_top_center();
        return;
    }
    if (create_badge()) {
        shown_ = true;
    }
}

void status_badge_overlay::hide() noexcept {
    destroy_badge();
}

} // namespace privacy_screen::win::indicator
