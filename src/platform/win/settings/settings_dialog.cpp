// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/settings/settings_dialog.hpp"

#include "app/resource_ids.h"
#include "product_info.h"

#include <commctrl.h>

#include <algorithm>
#include <charconv>
#include <string>
#include <vector>

namespace privacy_screen::win::settings {

namespace {

using infra::config::operation_mode;
using infra::config::settings;

constexpr wchar_t class_name[] = L"privacy_screen_settings_dialog";

constexpr int window_w = 520;
constexpr int window_h = 570;

enum control_id : int {
    id_ok                 = IDOK,
    id_cancel             = IDCANCEL,

    id_mode_manual        = 100,
    id_mode_auto          = 101,
    id_mode_always        = 102,

    id_edit_activate_ms   = 200,
    id_edit_deactivate_ms = 201,
    id_edit_arming_ms     = 202,
    id_edit_disarming_ms  = 203,

    id_listbox_processes  = 300,
    id_edit_new_process   = 301,
    id_btn_add            = 302,
    id_btn_remove         = 303,

    id_check_indicator    = 400,
};

struct dialog_state {
    settings result;
    bool     saved = false;
    HFONT    font  = nullptr;
};

std::wstring utf8_to_wide(std::string_view s) {
    if (s.empty()) {
        return {};
    }
    const int need = MultiByteToWideChar(CP_UTF8, 0, s.data(),
                                         static_cast<int>(s.size()),
                                         nullptr, 0);
    if (need <= 0) {
        return {};
    }
    std::wstring w(static_cast<std::size_t>(need), L'\0');
    const int written = MultiByteToWideChar(CP_UTF8, 0, s.data(),
                                            static_cast<int>(s.size()),
                                            w.data(), need);
    if (written <= 0) {
        return {};
    }
    return w;
}

std::string wide_to_utf8(std::wstring_view s) {
    if (s.empty()) {
        return {};
    }
    const int need = WideCharToMultiByte(CP_UTF8, 0, s.data(),
                                         static_cast<int>(s.size()),
                                         nullptr, 0, nullptr, nullptr);
    if (need <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(need), '\0');
    const int written = WideCharToMultiByte(CP_UTF8, 0, s.data(),
                                            static_cast<int>(s.size()),
                                            out.data(), need, nullptr, nullptr);
    if (written <= 0) {
        return {};
    }
    return out;
}

HWND make_control(HWND parent, const wchar_t* cls, const wchar_t* text,
                  DWORD style, int x, int y, int w, int h, int id, HFONT font) {
    HWND wnd = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                               x, y, w, h, parent,
                               reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                               GetModuleHandleW(nullptr), nullptr);
    if (wnd != nullptr && font != nullptr) {
        SendMessageW(wnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    return wnd;
}

void set_edit_number(HWND edit, std::uint32_t value) {
    wchar_t buf[32]{};
    _ultow_s(value, buf, 10);
    SetWindowTextW(edit, buf);
}

std::uint32_t get_edit_number(HWND edit, std::uint32_t fallback) {
    wchar_t buf[32]{};
    GetWindowTextW(edit, buf, 32);
    wchar_t* end = nullptr;
    const unsigned long v = wcstoul(buf, &end, 10);
    if (end == buf) {
        return fallback;
    }
    constexpr unsigned long max_ms = 300000UL; // 5 minutes
    return static_cast<std::uint32_t>(std::min(v, max_ms));
}

void populate_listbox(HWND listbox, const std::vector<std::string>& values) {
    SendMessageW(listbox, LB_RESETCONTENT, 0, 0);
    for (const auto& s : values) {
        const auto w = utf8_to_wide(s);
        SendMessageW(listbox, LB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(w.c_str()));
    }
}

std::vector<std::string> read_listbox(HWND listbox) {
    std::vector<std::string> out;
    const int count = static_cast<int>(SendMessageW(listbox, LB_GETCOUNT, 0, 0));
    for (int i = 0; i < count; ++i) {
        const int len = static_cast<int>(SendMessageW(listbox, LB_GETTEXTLEN,
                                                      static_cast<WPARAM>(i), 0));
        if (len <= 0) {
            continue;
        }
        std::wstring buf(static_cast<std::size_t>(len), L'\0');
        SendMessageW(listbox, LB_GETTEXT, static_cast<WPARAM>(i),
                     reinterpret_cast<LPARAM>(buf.data()));
        out.emplace_back(wide_to_utf8(buf));
    }
    return out;
}

void create_controls(HWND dlg, dialog_state& s) {
    HFONT& font = s.font;
    font = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    make_control(dlg, L"BUTTON", L"Mode",
                 BS_GROUPBOX, 10, 10, 490, 100, 0, font);
    HWND r1 = make_control(dlg, L"BUTTON", L"Manual",
                           BS_AUTORADIOBUTTON | WS_GROUP,
                           25, 35, 440, 20, id_mode_manual, font);
    HWND r2 = make_control(dlg, L"BUTTON", L"Auto-detect remote sessions",
                           BS_AUTORADIOBUTTON,
                           25, 60, 440, 20, id_mode_auto, font);
    HWND r3 = make_control(dlg, L"BUTTON", L"Always on",
                           BS_AUTORADIOBUTTON,
                           25, 85, 440, 20, id_mode_always, font);

    switch (s.result.mode) {
        case operation_mode::manual:      SendMessageW(r1, BM_SETCHECK, BST_CHECKED, 0); break;
        case operation_mode::auto_remote: SendMessageW(r2, BM_SETCHECK, BST_CHECKED, 0); break;
        case operation_mode::always_on:   SendMessageW(r3, BM_SETCHECK, BST_CHECKED, 0); break;
    }

    make_control(dlg, L"BUTTON", L"Delays (ms)",
                 BS_GROUPBOX, 10, 120, 490, 125, 0, font);

    make_control(dlg, L"STATIC", L"Activate delay:",
                 SS_LEFT, 25, 145, 180, 20, 0, font);
    HWND e1 = make_control(dlg, L"EDIT", L"",
                           ES_LEFT | ES_NUMBER | WS_BORDER,
                           210, 143, 100, 22, id_edit_activate_ms, font);

    make_control(dlg, L"STATIC", L"Deactivate delay:",
                 SS_LEFT, 25, 170, 180, 20, 0, font);
    HWND e2 = make_control(dlg, L"EDIT", L"",
                           ES_LEFT | ES_NUMBER | WS_BORDER,
                           210, 168, 100, 22, id_edit_deactivate_ms, font);

    make_control(dlg, L"STATIC", L"Arming:",
                 SS_LEFT, 25, 195, 180, 20, 0, font);
    HWND e3 = make_control(dlg, L"EDIT", L"",
                           ES_LEFT | ES_NUMBER | WS_BORDER,
                           210, 193, 100, 22, id_edit_arming_ms, font);

    make_control(dlg, L"STATIC", L"Disarming:",
                 SS_LEFT, 25, 220, 180, 20, 0, font);
    HWND e4 = make_control(dlg, L"EDIT", L"",
                           ES_LEFT | ES_NUMBER | WS_BORDER,
                           210, 218, 100, 22, id_edit_disarming_ms, font);

    set_edit_number(e1, s.result.auto_detect.activate_delay_ms);
    set_edit_number(e2, s.result.auto_detect.deactivate_delay_ms);
    set_edit_number(e3, s.result.transitions.arming_ms);
    set_edit_number(e4, s.result.transitions.disarming_ms);

    make_control(dlg, L"BUTTON", L"Remote-tool process watchlist",
                 BS_GROUPBOX, 10, 255, 490, 175, 0, font);

    HWND listbox = make_control(dlg, L"LISTBOX", L"",
                                LBS_NOTIFY | LBS_HASSTRINGS
                                 | WS_VSCROLL | WS_BORDER,
                                25, 280, 465, 100, id_listbox_processes, font);
    populate_listbox(listbox, s.result.auto_detect.processes);

    make_control(dlg, L"EDIT", L"",
                 ES_LEFT | WS_BORDER,
                 25, 388, 350, 22, id_edit_new_process, font);
    make_control(dlg, L"BUTTON", L"Add",
                 BS_PUSHBUTTON, 380, 388, 50, 22, id_btn_add, font);
    make_control(dlg, L"BUTTON", L"Remove",
                 BS_PUSHBUTTON, 437, 388, 55, 22, id_btn_remove, font);

    HWND chk = make_control(dlg, L"BUTTON", L"Show status indicator on remote capture",
                            BS_AUTOCHECKBOX,
                            10, 440, 490, 20, id_check_indicator, font);
    SendMessageW(chk, BM_SETCHECK,
                 s.result.indicator.enabled ? BST_CHECKED : BST_UNCHECKED, 0);

    make_control(dlg, L"BUTTON", L"OK",
                 BS_DEFPUSHBUTTON, 330, 473, 80, 26, id_ok, font);
    make_control(dlg, L"BUTTON", L"Cancel",
                 BS_PUSHBUTTON, 420, 473, 80, 26, id_cancel, font);
}

void harvest_controls(HWND dlg, dialog_state& s) {
    if (SendMessageW(GetDlgItem(dlg, id_mode_manual), BM_GETCHECK, 0, 0)
        == BST_CHECKED) {
        s.result.mode = operation_mode::manual;
    } else if (SendMessageW(GetDlgItem(dlg, id_mode_auto), BM_GETCHECK, 0, 0)
               == BST_CHECKED) {
        s.result.mode = operation_mode::auto_remote;
    } else {
        s.result.mode = operation_mode::always_on;
    }

    s.result.auto_detect.activate_delay_ms =
        get_edit_number(GetDlgItem(dlg, id_edit_activate_ms),
                        s.result.auto_detect.activate_delay_ms);
    s.result.auto_detect.deactivate_delay_ms =
        get_edit_number(GetDlgItem(dlg, id_edit_deactivate_ms),
                        s.result.auto_detect.deactivate_delay_ms);
    s.result.transitions.arming_ms =
        get_edit_number(GetDlgItem(dlg, id_edit_arming_ms),
                        s.result.transitions.arming_ms);
    s.result.transitions.disarming_ms =
        get_edit_number(GetDlgItem(dlg, id_edit_disarming_ms),
                        s.result.transitions.disarming_ms);

    // Watchlist
    s.result.auto_detect.processes = read_listbox(GetDlgItem(dlg, id_listbox_processes));

    // Indicator
    s.result.indicator.enabled =
        SendMessageW(GetDlgItem(dlg, id_check_indicator), BM_GETCHECK, 0, 0)
        == BST_CHECKED;
}

void handle_add(HWND dlg) {
    HWND edit    = GetDlgItem(dlg, id_edit_new_process);
    HWND listbox = GetDlgItem(dlg, id_listbox_processes);

    // Buffer sized from the actual text length so a pasted name near
    // MAX_PATH is not truncated to 255 wchars.
    const int edit_len = GetWindowTextLengthW(edit);
    if (edit_len <= 0 || edit_len > 32767) {
        return;
    }
    std::wstring raw(static_cast<std::size_t>(edit_len) + 1, L'\0');
    GetWindowTextW(edit, raw.data(), edit_len + 1);
    raw.resize(static_cast<std::size_t>(edit_len));

    std::wstring_view name{raw};
    while (!name.empty() && iswspace(name.front())) { name.remove_prefix(1); }
    while (!name.empty() && iswspace(name.back()))  { name.remove_suffix(1); }
    if (name.empty()) {
        return;
    }

    const std::wstring candidate{name};

    // Reject case-insensitive duplicates. Each probe buffer is sized
    // from LB_GETTEXTLEN so long entries compare correctly instead of
    // colliding on their 255-wchar truncation.
    const int count = static_cast<int>(SendMessageW(listbox, LB_GETCOUNT, 0, 0));
    for (int i = 0; i < count; ++i) {
        const int entry_len = static_cast<int>(
            SendMessageW(listbox, LB_GETTEXTLEN, static_cast<WPARAM>(i), 0));
        if (entry_len <= 0) {
            continue;
        }
        std::wstring existing(static_cast<std::size_t>(entry_len) + 1, L'\0');
        SendMessageW(listbox, LB_GETTEXT, static_cast<WPARAM>(i),
                     reinterpret_cast<LPARAM>(existing.data()));
        existing.resize(static_cast<std::size_t>(entry_len));
        if (_wcsicmp(existing.c_str(), candidate.c_str()) == 0) {
            SetWindowTextW(edit, L"");
            return;
        }
    }

    SendMessageW(listbox, LB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(candidate.c_str()));
    SetWindowTextW(edit, L"");
}

void handle_remove(HWND dlg) {
    HWND listbox = GetDlgItem(dlg, id_listbox_processes);
    const int sel = static_cast<int>(SendMessageW(listbox, LB_GETCURSEL, 0, 0));
    if (sel == LB_ERR) {
        return;
    }
    SendMessageW(listbox, LB_DELETESTRING, static_cast<WPARAM>(sel), 0);
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* state = reinterpret_cast<dialog_state*>(
                      GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
        case WM_CREATE: {
            auto* cs    = reinterpret_cast<CREATESTRUCTW*>(lp);
            auto* fresh = reinterpret_cast<dialog_state*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                              reinterpret_cast<LONG_PTR>(fresh));
            create_controls(hwnd, *fresh);
            return 0;
        }

        case WM_COMMAND: {
            if (state == nullptr) {
                break;
            }
            switch (LOWORD(wp)) {
                case id_ok:
                    harvest_controls(hwnd, *state);
                    state->saved = true;
                    DestroyWindow(hwnd);
                    return 0;
                case id_cancel:
                    DestroyWindow(hwnd);
                    return 0;
                case id_btn_add:
                    handle_add(hwnd);
                    return 0;
                case id_btn_remove:
                    handle_remove(hwnd);
                    return 0;
                default:
                    break;
            }
            return 0;
        }

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            if (state != nullptr && state->font != nullptr) {
                DeleteObject(state->font);
                state->font = nullptr;
            }
            // Not a PostQuitMessage: a nested pump must not post
            // WM_QUIT into the outer loop.
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool ensure_class_registered() {
    static bool registered = false;
    if (registered) {
        return true;
    }
    HINSTANCE inst     = GetModuleHandleW(nullptr);
    HICON     app_icon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APPICON));
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = &wnd_proc;
    wc.hInstance     = inst;
    wc.hIcon         = app_icon;
    wc.hIconSm       = app_icon;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = class_name;
    const ATOM atom = RegisterClassExW(&wc);
    if (atom == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }
    registered = true;
    return true;
}

} // namespace

std::optional<settings>
settings_dialog::show(HWND owner, const settings& initial) {
    if (!ensure_class_registered()) {
        return std::nullopt;
    }

    // Enable modern Common Controls visual styles.
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC  = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    dialog_state state{initial, false, nullptr};

    // Center on the monitor that owns the tray window so multi-monitor
    // users whose taskbar lives on a secondary display see the dialog
    // there.
    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    HMONITOR mon = (owner != nullptr)
                       ? MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST)
                       : MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (mon != nullptr && GetMonitorInfoW(mon, &mi) != 0) {
        const int work_w = mi.rcWork.right - mi.rcWork.left;
        const int work_h = mi.rcWork.bottom - mi.rcWork.top;
        x = mi.rcWork.left + (work_w - window_w) / 2;
        y = mi.rcWork.top  + (work_h - window_h) / 2;
    }

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME,
                               class_name,
                               PRIVACY_SCREEN_DISPLAY_NAME_W L" Settings",
                               WS_POPUP | WS_CAPTION | WS_SYSMENU,
                               x, y, window_w, window_h,
                               owner,
                               nullptr,
                               GetModuleHandleW(nullptr),
                               &state);
    if (dlg == nullptr) {
        return std::nullopt;
    }

    ShowWindow(dlg, SW_SHOW);
    UpdateWindow(dlg);

    if (owner != nullptr) {
        EnableWindow(owner, FALSE);
    }

    // Nested modal pump. On WM_QUIT (GetMessageW returns 0) re-post it
    // so the outer top-level loop terminates cleanly on shutdown. Also
    // tear the dialog down explicitly: `state` lives on this stack and
    // the dialog procedure still holds a pointer to it via
    // GWLP_USERDATA, so the window must die before we return.
    MSG msg{};
    while (IsWindow(dlg)) {
        const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
        if (got == 0) {
            PostQuitMessage(static_cast<int>(msg.wParam));
            DestroyWindow(dlg);
            break;
        }
        if (got < 0) {
            DestroyWindow(dlg);
            break;
        }
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (owner != nullptr) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }

    return state.saved ? std::optional<settings>{state.result} : std::nullopt;
}

} // namespace privacy_screen::win::settings
