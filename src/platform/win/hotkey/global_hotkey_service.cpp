// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/hotkey/global_hotkey_service.hpp"

#include "platform/win/common/hresult.hpp"

#include <string>
#include <utility>

namespace privacy_screen::win::hotkey {

std::string describe_chord(std::uint32_t modifiers, std::uint32_t virtual_key) {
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

global_hotkey_service::global_hotkey_service(HWND owner)
    : owner_(owner) {}

global_hotkey_service::~global_hotkey_service() {
    for (const auto& [id, _] : handlers_) {
        UnregisterHotKey(owner_, id);
    }
}

std::expected<void, HRESULT> global_hotkey_service::register_hotkey(hotkey_id      id,
                                                                    std::uint32_t  modifiers,
                                                                    std::uint32_t  virtual_key,
                                                                    hotkey_handler handler) {
    if (owner_ == nullptr || virtual_key == 0) {
        return std::unexpected(E_INVALIDARG);
    }

    // Registering an id again replaces its previous binding.
    unregister_hotkey(id);

    if (RegisterHotKey(owner_, id, modifiers | MOD_NOREPEAT, virtual_key) == 0) {
        return std::unexpected(last_error_hresult());
    }
    handlers_.emplace(id, std::move(handler));
    return {};
}

bool global_hotkey_service::unregister_hotkey(hotkey_id id) noexcept {
    if (handlers_.erase(id) == 0) {
        return false;
    }
    return UnregisterHotKey(owner_, id) != 0;
}

bool global_hotkey_service::is_registered(hotkey_id id) const noexcept {
    return handlers_.contains(id);
}

bool global_hotkey_service::dispatch(hotkey_id id) noexcept {
    const auto it = handlers_.find(id);
    if (it == handlers_.end()) {
        return false;
    }
    try {
        it->second();
    } catch (...) {
    }
    return true;
}

} // namespace privacy_screen::win::hotkey
