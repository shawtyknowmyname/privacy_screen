// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/hotkey/global_hotkey_service.hpp"

#include "core/logging/log.hpp"
#include "platform/win/common/hresult.hpp"

#include <utility>

namespace privacy_screen::win::hotkey {

namespace {

std::string describe_combo(std::uint32_t modifiers, std::uint32_t virtual_key) {
    std::string s;
    if ((modifiers & MOD_CONTROL) != 0U) {
        s += "Ctrl + ";
    }
    if ((modifiers & MOD_ALT) != 0U) {
        s += "Alt + ";
    }
    if ((modifiers & MOD_SHIFT) != 0U) {
        s += "Shift + ";
    }
    if ((modifiers & MOD_WIN) != 0U) {
        s += "Win + ";
    }

    if (virtual_key >= 'A' && virtual_key <= 'Z') {
        s += static_cast<char>(virtual_key);
    } else if (virtual_key >= VK_F1 && virtual_key <= VK_F24) {
        s += 'F';
        s += std::to_string(virtual_key - VK_F1 + 1);
    } else {
        s += '?';
    }
    return s;
}

} // namespace

global_hotkey_service::global_hotkey_service(HWND owner)
    : owner_(owner) {}

global_hotkey_service::~global_hotkey_service() {
    for (const auto& [id, _] : table_) {
        UnregisterHotKey(owner_, id);
    }
}

hotkey_service::register_result global_hotkey_service::register_hotkey(hotkey_id      id,
                                                                       std::uint32_t  modifiers,
                                                                       std::uint32_t  virtual_key,
                                                                       hotkey_handler handler) {
    if (owner_ == nullptr || virtual_key == 0) {
        return register_result::invalid_argument;
    }

    // Registering an id again replaces its previous binding.
    if (table_.contains(id)) {
        UnregisterHotKey(owner_, id);
        table_.erase(id);
    }

    if (RegisterHotKey(owner_, id, modifiers | MOD_NOREPEAT, virtual_key) == 0) {
        const DWORD error = GetLastError();
        core::logging::warning("Hotkey {} could not be registered ({})",
                               describe_combo(modifiers, virtual_key),
                               hresult_text{HRESULT_FROM_WIN32(error)});
        switch (error) {
            case ERROR_HOTKEY_ALREADY_REGISTERED:
                return register_result::already_registered;
            case ERROR_INVALID_PARAMETER:
                return register_result::invalid_argument;
            default:
                return register_result::failed;
        }
    }
    table_.emplace(id, registration{std::move(handler), describe_combo(modifiers, virtual_key)});
    return register_result::ok;
}

bool global_hotkey_service::unregister_hotkey(hotkey_id id) noexcept {
    if (!table_.contains(id)) {
        return false;
    }
    const bool ok = UnregisterHotKey(owner_, id) != 0;
    table_.erase(id);
    return ok;
}

std::string_view global_hotkey_service::describe(hotkey_id id) const noexcept {
    if (const auto it = table_.find(id); it != table_.end()) {
        return it->second.description;
    }
    return {};
}

bool global_hotkey_service::dispatch(hotkey_id id) noexcept {
    const auto it = table_.find(id);
    if (it == table_.end()) {
        return false;
    }
    try {
        it->second.handler();
    } catch (...) {
    }
    return true;
}

} // namespace privacy_screen::win::hotkey
