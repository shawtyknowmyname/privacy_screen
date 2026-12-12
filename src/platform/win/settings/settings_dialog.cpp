// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/settings/settings_dialog.hpp"

#include "core/logging/log.hpp"
#include "core/settings/watchlist.hpp"
#include "platform/win/common/hresult.hpp"
#include "platform/win/common/unicode.hpp"
#include "platform/win/settings/settings_dialog_ids.h"
#include "product_info.h"

#include <windows.h>
#include <commctrl.h>
#include <windowsx.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <new>
#include <utility>

namespace privacy_screen::win::settings {

namespace {

using core::operation_mode;

// `core::max_delay_ms` has six digits.
constexpr int delay_digits = 6;

constexpr std::array automatic_controls{
    IDC_AUTO_GROUP,       IDC_ACTIVATE_LABEL, IDC_ACTIVATE_MS,     IDC_ACTIVATE_UNIT,
    IDC_DEACTIVATE_LABEL, IDC_DEACTIVATE_MS,  IDC_DEACTIVATE_UNIT, IDC_PROCESSES_LABEL,
    IDC_PROCESSES,        IDC_NEW_PROCESS,
};

int radio_for(operation_mode mode) noexcept {
    switch (mode) {
        case operation_mode::manual:
            return IDC_MODE_MANUAL;
        case operation_mode::always_on:
            return IDC_MODE_ALWAYS;
        case operation_mode::auto_remote:
            break;
    }
    return IDC_MODE_AUTO;
}

std::wstring text_of(HWND control) {
    const int    length = std::max(GetWindowTextLengthW(control), 0);
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    const int    copied = GetWindowTextW(control, text.data(), length + 1);
    text.resize(static_cast<std::size_t>(std::max(copied, 0)));
    return text;
}

// Empty when the field holds anything but a number within the limit.
std::optional<std::uint32_t> delay_in(HWND edit) {
    const std::wstring text = text_of(edit);
    if (text.empty() || text.size() > delay_digits) {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    for (const wchar_t digit : text) {
        if (digit < L'0' || digit > L'9') {
            return std::nullopt;
        }
        value = value * 10 + static_cast<std::uint32_t>(digit - L'0');
    }
    if (value > core::max_delay_ms) {
        return std::nullopt;
    }
    return value;
}

// Selects the field's text so the next keystroke replaces it.
void point_at(HWND dialog, HWND edit, const wchar_t* title, const std::wstring& text) noexcept {
    SendMessageW(dialog, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(edit), TRUE);
    Edit_SetSel(edit, 0, -1);
    EDITBALLOONTIP tip{
        .cbStruct = sizeof(tip), .pszTitle = title, .pszText = text.c_str(), .ttiIcon = TTI_ERROR};
    Edit_ShowBalloonTip(edit, &tip);
}

// Centred on the monitor the user clicked the tray icon on, rather than on the hidden owner.
void place_near_cursor(HWND dialog) noexcept {
    POINT cursor{};
    GetCursorPos(&cursor);
    MONITORINFO monitor{.cbSize = sizeof(monitor)};
    RECT        bounds{};
    if (GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &monitor) == 0
        || GetWindowRect(dialog, &bounds) == 0) {
        return;
    }
    const RECT& work = monitor.rcWork;
    const int   x    = work.left + ((work.right - work.left) - (bounds.right - bounds.left)) / 2;
    const int   y    = work.top + ((work.bottom - work.top) - (bounds.bottom - bounds.top)) / 2;
    SetWindowPos(dialog, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

} // namespace

settings_dialog::settings_dialog(HWND owner, std::wstring hotkey, ok_handler on_ok)
    : owner_(owner),
      hotkey_(std::move(hotkey)),
      on_ok_(std::move(on_ok)) {}

settings_dialog::~settings_dialog() {
    close();
}

void settings_dialog::open(const core::settings& current) noexcept {
    if (window_ != nullptr) {
        SetForegroundWindow(window_);
        return;
    }
    try {
        shown_     = current;
        processes_ = current.auto_detect.processes;
    } catch (const std::bad_alloc&) {
        core::logging::error("The settings dialog could not be opened for lack of memory");
        return;
    }
    // `procedure` records the window while it is being created.
    if (CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), owner_,
                           &settings_dialog::procedure, reinterpret_cast<LPARAM>(this))
        == nullptr) {
        core::logging::error("The settings dialog could not be opened ({})",
                             hresult_text{last_error_hresult()});
        return;
    }
    place_near_cursor(window_);
    ShowWindow(window_, SW_SHOW);
    SetForegroundWindow(window_);
}

void settings_dialog::close() noexcept {
    if (window_ != nullptr) {
        DestroyWindow(window_);
    }
}

bool settings_dialog::translate(MSG& message) noexcept {
    return window_ != nullptr && IsDialogMessageW(window_, &message) != FALSE;
}

INT_PTR CALLBACK settings_dialog::procedure(HWND window, UINT message, WPARAM wparam,
                                            LPARAM lparam) noexcept {
    if (message == WM_INITDIALOG) {
        SetWindowLongPtrW(window, DWLP_USER, lparam);
        reinterpret_cast<settings_dialog*>(lparam)->window_ = window;
    }
    auto* self = reinterpret_cast<settings_dialog*>(GetWindowLongPtrW(window, DWLP_USER));
    if (self == nullptr) {
        return FALSE;
    }
    if (message == WM_NCDESTROY) {
        self->window_ = nullptr;
        return FALSE;
    }
    try {
        return self->handle(message, wparam, lparam);
    } catch (const std::bad_alloc&) {
        core::logging::error("The settings dialog ran out of memory");
        return FALSE;
    }
}

INT_PTR settings_dialog::handle(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_INITDIALOG:
            fill();
            return TRUE;
        case WM_COMMAND:
            on_command(LOWORD(wparam), HIWORD(wparam));
            return TRUE;
        case WM_VKEYTOITEM:
            if (reinterpret_cast<HWND>(lparam) == item(IDC_PROCESSES)
                && LOWORD(wparam) == VK_DELETE) {
                remove_selected_process();
                return -2;
            }
            return -1;
        default:
            return FALSE;
    }
}

void settings_dialog::on_command(int id, int code) {
    switch (id) {
        case IDC_MODE_AUTO:
        case IDC_MODE_MANUAL:
        case IDC_MODE_ALWAYS:
            if (code == BN_CLICKED) {
                enable_automatic_controls();
            }
            return;
        case IDC_PROCESSES:
            if (code == LBN_SELCHANGE) {
                enable_list_buttons();
            }
            return;
        case IDC_NEW_PROCESS:
            if (code == EN_CHANGE) {
                enable_list_buttons();
            }
            return;
        case IDC_ADD_PROCESS:
            (void)add_process();
            return;
        case IDC_REMOVE_PROCESS:
            remove_selected_process();
            return;
        case IDOK:
            accept();
            return;
        case IDCANCEL:
            close();
            return;
        default:
            return;
    }
}

void settings_dialog::fill() {
    SetWindowTextW(window_, std::format(L"{} Settings", PRIVACY_SCREEN_DISPLAY_NAME_W).c_str());
    SetDlgItemTextW(window_, IDC_MODE_MANUAL,
                    std::format(L"&Only with {} or the tray menu", hotkey_).c_str());
    CheckRadioButton(window_, IDC_MODE_AUTO, IDC_MODE_ALWAYS, radio_for(shown_.mode));

    for (const auto [id, value] :
         {std::pair{IDC_ACTIVATE_MS, shown_.auto_detect.activate_delay_ms},
          std::pair{IDC_DEACTIVATE_MS, shown_.auto_detect.deactivate_delay_ms}}) {
        Edit_LimitText(item(id), delay_digits);
        SetDlgItemInt(window_, id, value, FALSE);
    }

    const HWND list = item(IDC_PROCESSES);
    for (const auto& name : processes_) {
        ListBox_AddString(list, utf8_to_wide(name).c_str());
    }
    Edit_SetCueBannerTextFocused(item(IDC_NEW_PROCESS), L"e.g. parsecd.exe", TRUE);

    CheckDlgButton(window_, IDC_BADGE, shown_.indicator.enabled ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(window_, IDC_START_WITH_WINDOWS,
                   shown_.startup.start_with_windows ? BST_CHECKED : BST_UNCHECKED);
    enable_automatic_controls();
}

void settings_dialog::accept() {
    // Enter in the name field adds the name rather than closing the dialog.
    if (const HWND name = item(IDC_NEW_PROCESS);
        GetFocus() == name && GetWindowTextLengthW(name) > 0) {
        (void)add_process();
        return;
    }
    const auto edited = read_form();
    if (!edited) {
        return;
    }
    on_ok_(shown_, *edited);
    close();
}

std::optional<core::settings> settings_dialog::read_form() {
    core::settings edited = shown_;
    edited.mode =
        IsDlgButtonChecked(window_, IDC_MODE_MANUAL) == BST_CHECKED   ? operation_mode::manual
        : IsDlgButtonChecked(window_, IDC_MODE_ALWAYS) == BST_CHECKED ? operation_mode::always_on
                                                                      : operation_mode::auto_remote;
    const bool automatic = edited.mode == operation_mode::auto_remote;

    for (const auto [id, field] :
         {std::pair{IDC_ACTIVATE_MS, &edited.auto_detect.activate_delay_ms},
          std::pair{IDC_DEACTIVATE_MS, &edited.auto_detect.deactivate_delay_ms}}) {
        if (const auto value = delay_in(item(id))) {
            *field = *value;
        } else if (automatic) {
            point_at(
                window_, item(id), L"Delay out of range",
                std::format(L"Enter a number of milliseconds from 0 to {}.", core::max_delay_ms));
            return std::nullopt;
        }
        // Outside automatic mode the field is disabled, so a number left half typed there keeps
        // the delay it had.
    }

    // A name typed but not added yet is one the user meant to add.
    if (automatic && GetWindowTextLengthW(item(IDC_NEW_PROCESS)) > 0 && !add_process()) {
        return std::nullopt;
    }
    edited.auto_detect.processes = processes_;

    edited.indicator.enabled = IsDlgButtonChecked(window_, IDC_BADGE) == BST_CHECKED;
    edited.startup.start_with_windows =
        IsDlgButtonChecked(window_, IDC_START_WITH_WINDOWS) == BST_CHECKED;
    return edited;
}

bool settings_dialog::add_process() {
    const HWND name  = item(IDC_NEW_PROCESS);
    const auto entry = core::watchlist::entry_for(wide_to_utf8(text_of(name)));
    if (!entry) {
        point_at(window_, name, L"Not a program name",
                 L"Type the file name of a program, such as parsecd.exe.");
        return false;
    }
    const HWND list     = item(IDC_PROCESSES);
    auto       position = core::watchlist::position_of(processes_, *entry);
    if (!position) {
        processes_.push_back(*entry);
        ListBox_AddString(list, utf8_to_wide(*entry).c_str());
        position = processes_.size() - 1;
    }
    ListBox_SetCurSel(list, static_cast<int>(*position));
    SetWindowTextW(name, L"");
    enable_list_buttons();
    return true;
}

void settings_dialog::remove_selected_process() {
    const HWND list     = item(IDC_PROCESSES);
    const int  selected = ListBox_GetCurSel(list);
    if (selected == LB_ERR || static_cast<std::size_t>(selected) >= processes_.size()) {
        return;
    }
    ListBox_DeleteString(list, selected);
    processes_.erase(processes_.begin() + selected);
    // Keeps a selection, so that Delete can go on removing.
    if (const int count = ListBox_GetCount(list); count > 0) {
        ListBox_SetCurSel(list, std::min(selected, count - 1));
    }
    enable_list_buttons();
}

void settings_dialog::enable_automatic_controls() noexcept {
    const bool automatic = IsDlgButtonChecked(window_, IDC_MODE_AUTO) == BST_CHECKED;
    for (const int id : automatic_controls) {
        enable(id, automatic);
    }
    enable_list_buttons();
}

void settings_dialog::enable_list_buttons() noexcept {
    const bool automatic = IsDlgButtonChecked(window_, IDC_MODE_AUTO) == BST_CHECKED;
    enable(IDC_REMOVE_PROCESS, automatic && ListBox_GetCurSel(item(IDC_PROCESSES)) != LB_ERR);
    enable(IDC_ADD_PROCESS, automatic && GetWindowTextLengthW(item(IDC_NEW_PROCESS)) > 0);
}

void settings_dialog::enable(int id, bool enabled) noexcept {
    const HWND control = item(id);
    // A disabled control loses the focus without passing it on, which would leave the keyboard
    // with nowhere to go.
    if (!enabled && GetFocus() == control) {
        SendMessageW(window_, WM_NEXTDLGCTL, 0, FALSE);
    }
    EnableWindow(control, enabled ? TRUE : FALSE);
}

HWND settings_dialog::item(int id) const noexcept {
    return GetDlgItem(window_, id);
}

} // namespace privacy_screen::win::settings
