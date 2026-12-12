// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/events/event_bus.hpp"

namespace privacy_screen::core {

void event_bus::push(session_event ev) noexcept {
    try {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(ev);
    } catch (...) {
        // Drop on allocation failure; detectors are polled, so a lost event
        // only costs a UI notification.
    }
}

std::optional<session_event> event_bus::try_pop() noexcept {
    try {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) {
            return std::nullopt;
        }
        auto ev = queue_.front();
        queue_.pop();
        return ev;
    } catch (...) {
        return std::nullopt;
    }
}

std::size_t event_bus::size() const noexcept {
    try {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    } catch (...) {
        return 0;
    }
}

void event_bus::clear() noexcept {
    try {
        std::lock_guard<std::mutex> lock(mutex_);
        std::queue<session_event>   empty;
        queue_.swap(empty);
    } catch (...) {
    }
}

} // namespace privacy_screen::core
