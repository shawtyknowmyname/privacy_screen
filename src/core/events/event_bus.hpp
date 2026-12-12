// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/session_event.hpp"

#include <cstddef>
#include <mutex>
#include <optional>
#include <queue>

namespace privacy_screen::core {

/// Thread-safe fan-in queue for `session_event`. Consumer (main thread)
/// drains via `try_pop`; producers call `push`. `push` drops silently on
/// allocation failure.
class event_bus {
public:
    event_bus()                            = default;
    event_bus(const event_bus&)            = delete;
    event_bus(event_bus&&)                 = delete;
    event_bus& operator=(const event_bus&) = delete;
    event_bus& operator=(event_bus&&)      = delete;
    ~event_bus()                           = default;

    void push(session_event ev) noexcept;

    [[nodiscard]] std::optional<session_event> try_pop() noexcept;

    [[nodiscard]] std::size_t size() const noexcept;

    void clear() noexcept;

private:
    mutable std::mutex        mutex_;
    std::queue<session_event> queue_;
};

} // namespace privacy_screen::core
