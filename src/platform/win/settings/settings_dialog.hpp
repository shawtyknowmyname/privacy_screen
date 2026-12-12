// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/settings.hpp"

#include <windows.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace privacy_screen::win::settings {

/// The settings window. It stays open while the app goes on working, and there is only ever one:
/// opening it again brings the open one to the front. Changes apply only on OK.
///
/// Call on the thread that runs the message loop, which must offer every message to `translate`
/// first.
class settings_dialog {
public:
    /// Called on OK with the settings the dialog opened with and the edited ones.
    using ok_handler = std::move_only_function<void(const core::settings& shown,
                                                    const core::settings& edited) noexcept>;

    /// `hotkey` names the chord that turns privacy mode on and off.
    settings_dialog(HWND owner, std::wstring hotkey, ok_handler on_ok);

    settings_dialog(const settings_dialog&)            = delete;
    settings_dialog(settings_dialog&&)                 = delete;
    settings_dialog& operator=(const settings_dialog&) = delete;
    settings_dialog& operator=(settings_dialog&&)      = delete;
    ~settings_dialog();

    /// Shows `current`, or brings the open dialog to the front.
    void open(const core::settings& current) noexcept;

    void close() noexcept;

    /// Gives the open dialog its keyboard handling: Tab, Enter, Esc and the access keys. Returns
    /// true if the dialog took `message`.
    [[nodiscard]] bool translate(MSG& message) noexcept;

private:
    static INT_PTR CALLBACK procedure(HWND window, UINT message, WPARAM wparam,
                                      LPARAM lparam) noexcept;

    INT_PTR handle(UINT message, WPARAM wparam, LPARAM lparam);
    void    on_command(int id, int code);

    void fill();
    void accept();

    /// The edited settings, or empty after pointing the user at a field that needs fixing.
    [[nodiscard]] std::optional<core::settings> read_form();

    /// Adds the typed name to the list, or selects it if it is there already. Returns false after
    /// telling the user the name cannot be a program.
    bool add_process();
    void remove_selected_process();

    void enable_automatic_controls() noexcept;
    void enable_list_buttons() noexcept;
    void enable(int id, bool enabled) noexcept;

    [[nodiscard]] HWND item(int id) const noexcept;

    HWND         owner_;
    std::wstring hotkey_;
    ok_handler   on_ok_;

    HWND                     window_ = nullptr;
    core::settings           shown_;
    std::vector<std::string> processes_;
};

} // namespace privacy_screen::win::settings
