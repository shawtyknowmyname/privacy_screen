// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/settings/settings_dialog.hpp"

#include "platform/win/settings/settings_dialog_ids.h"

#include <windows.h>

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using privacy_screen::core::operation_mode;
using privacy_screen::core::settings;
using privacy_screen::win::settings::settings_dialog;

// Dialogs this thread created, by the class every dialog box shares.
std::vector<HWND> open_dialogs() {
    std::vector<HWND> found;
    EnumThreadWindows(
        GetCurrentThreadId(),
        [](HWND window, LPARAM list) -> BOOL {
            wchar_t name[16]{};
            GetClassNameW(window, name, 16);
            if (std::wstring_view(name) == L"#32770") {
                reinterpret_cast<std::vector<HWND>*>(list)->push_back(window);
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&found));
    return found;
}

class settings_dialog_test : public testing::Test {
protected:
    settings_dialog_test() {
        initial_.auto_detect.processes = {"parsecd.exe"};
    }

    HWND open() {
        dialog_.open(initial_);
        const auto dialogs = open_dialogs();
        return dialogs.size() == 1 ? dialogs.front() : nullptr;
    }

    void click(HWND window, int id) {
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED),
                     reinterpret_cast<LPARAM>(GetDlgItem(window, id)));
    }

    void choose_mode(HWND window, int id) {
        CheckRadioButton(window, IDC_MODE_AUTO, IDC_MODE_ALWAYS, id);
        click(window, id);
    }

    settings                                     initial_;
    std::optional<std::pair<settings, settings>> reported_;
    settings_dialog                              dialog_{nullptr, L"Ctrl+Alt+B",
                            [this](const settings& shown, const settings& edited) noexcept {
                                reported_.emplace(shown, edited);
                            }};
};

} // namespace

TEST_F(settings_dialog_test, ok_reports_what_was_shown_and_what_was_edited) {
    const HWND window = open();
    ASSERT_NE(window, nullptr);
    SetDlgItemTextW(window, IDC_ACTIVATE_MS, L"2500");
    CheckDlgButton(window, IDC_BADGE, BST_UNCHECKED);

    click(window, IDOK);

    ASSERT_TRUE(reported_);
    EXPECT_EQ(reported_->first, initial_);
    EXPECT_EQ(reported_->second.auto_detect.activate_delay_ms, 2500U);
    EXPECT_FALSE(reported_->second.indicator.enabled);
    EXPECT_TRUE(open_dialogs().empty());
}

TEST_F(settings_dialog_test, cancel_reports_nothing) {
    const HWND window = open();
    ASSERT_NE(window, nullptr);

    click(window, IDCANCEL);

    EXPECT_FALSE(reported_);
    EXPECT_TRUE(open_dialogs().empty());
}

TEST_F(settings_dialog_test, opening_again_keeps_a_single_dialog) {
    const HWND first = open();

    EXPECT_EQ(open(), first);
}

TEST_F(settings_dialog_test, names_the_hotkey_for_manual_mode) {
    const HWND window = open();
    ASSERT_NE(window, nullptr);

    wchar_t label[64]{};
    GetDlgItemTextW(window, IDC_MODE_MANUAL, label, 64);
    EXPECT_STREQ(label, L"&Only with Ctrl+Alt+B or the tray menu");
}

TEST_F(settings_dialog_test, a_delay_out_of_range_keeps_the_dialog_open) {
    const HWND window = open();
    ASSERT_NE(window, nullptr);
    SetDlgItemTextW(window, IDC_DEACTIVATE_MS, L"300001");

    click(window, IDOK);

    EXPECT_FALSE(reported_);
    EXPECT_EQ(open_dialogs().size(), 1U);
}

// The delay fields are disabled outside automatic mode, so nothing there can be fixed.
TEST_F(settings_dialog_test, outside_automatic_mode_a_broken_delay_keeps_its_value) {
    const HWND window = open();
    ASSERT_NE(window, nullptr);
    SetDlgItemTextW(window, IDC_ACTIVATE_MS, L"");
    choose_mode(window, IDC_MODE_MANUAL);
    EXPECT_FALSE(IsWindowEnabled(GetDlgItem(window, IDC_ACTIVATE_MS)));

    click(window, IDOK);

    ASSERT_TRUE(reported_);
    EXPECT_EQ(reported_->second.mode, operation_mode::manual);
    EXPECT_EQ(reported_->second.auto_detect.activate_delay_ms,
              initial_.auto_detect.activate_delay_ms);
}

TEST_F(settings_dialog_test, adds_a_program_by_name) {
    const HWND window = open();
    ASSERT_NE(window, nullptr);
    SetDlgItemTextW(window, IDC_NEW_PROCESS, L"  MeshAgent ");
    click(window, IDC_ADD_PROCESS);
    // Already on the list in another case, so it is not added again.
    SetDlgItemTextW(window, IDC_NEW_PROCESS, L"PARSECD.EXE");
    click(window, IDC_ADD_PROCESS);

    click(window, IDOK);

    ASSERT_TRUE(reported_);
    EXPECT_EQ(reported_->second.auto_detect.processes,
              (std::vector<std::string>{"parsecd.exe", "MeshAgent.exe"}));
}

TEST_F(settings_dialog_test, ok_adds_a_name_typed_but_not_added) {
    const HWND window = open();
    ASSERT_NE(window, nullptr);
    SetDlgItemTextW(window, IDC_NEW_PROCESS, L"winvnc");

    click(window, IDOK);

    ASSERT_TRUE(reported_);
    EXPECT_EQ(reported_->second.auto_detect.processes,
              (std::vector<std::string>{"parsecd.exe", "winvnc.exe"}));
}

TEST_F(settings_dialog_test, a_name_that_cannot_be_a_program_keeps_the_dialog_open) {
    const HWND window = open();
    ASSERT_NE(window, nullptr);
    SetDlgItemTextW(window, IDC_NEW_PROCESS, L"what?");

    click(window, IDOK);

    EXPECT_FALSE(reported_);
}

TEST_F(settings_dialog_test, enter_in_the_name_field_adds_the_name) {
    const HWND window = open();
    ASSERT_NE(window, nullptr);
    SetDlgItemTextW(window, IDC_NEW_PROCESS, L"winvnc");
    SetFocus(GetDlgItem(window, IDC_NEW_PROCESS));

    click(window, IDOK);

    EXPECT_FALSE(reported_);
    EXPECT_EQ(SendDlgItemMessageW(window, IDC_PROCESSES, LB_GETCOUNT, 0, 0), 2);
}

TEST_F(settings_dialog_test, removes_the_selected_program) {
    const HWND window = open();
    ASSERT_NE(window, nullptr);
    SendDlgItemMessageW(window, IDC_PROCESSES, LB_SETCURSEL, 0, 0);

    click(window, IDC_REMOVE_PROCESS);
    click(window, IDOK);

    ASSERT_TRUE(reported_);
    EXPECT_TRUE(reported_->second.auto_detect.processes.empty());
}
