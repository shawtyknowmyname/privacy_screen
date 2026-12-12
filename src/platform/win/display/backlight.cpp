// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/backlight.hpp"

#include "core/logging/log.hpp"

#include <chrono>
#include <cstdint>
#include <new>
#include <optional>
#include <thread>
#include <utility>

namespace privacy_screen::win::display {

namespace {

// A driver still busy with an earlier change can refuse the next one for a moment, and a refused
// restore leaves the screen dark.
constexpr int  restore_attempts    = 3;
constexpr auto restore_retry_delay = std::chrono::milliseconds(200);

} // namespace

// Used only by jobs on the worker, which run one at a time.
struct backlight::panel {
    explicit panel(std::unique_ptr<backlight_device> source) noexcept
        : device(std::move(source)) {}

    void dim() noexcept {
        const auto level = device->level();
        if (!level) {
            if (!unreadable_logged) {
                core::logging::info("The backlight level could not be read, so privacy mode "
                                    "covers the screen without dimming it");
                unreadable_logged = true;
            }
            return;
        }
        unreadable_logged = false;

        if (*level > 0) {
            saved = *level;
        }
        // At 0 with nothing saved, a restore would have to guess a level.
        if (!saved) {
            return;
        }
        if (!device->set_level(0)) {
            core::logging::warning("The backlight could not be dimmed");
        }
    }

    void restore() noexcept {
        if (!saved) {
            return;
        }
        for (int attempt = 1;; ++attempt) {
            if (device->set_level(*saved)) {
                saved.reset();
                return;
            }
            if (attempt == restore_attempts) {
                break;
            }
            std::this_thread::sleep_for(restore_retry_delay);
        }
        core::logging::error("The backlight could not be restored to {}%", *saved);
    }

    std::unique_ptr<backlight_device> device;
    std::optional<std::uint8_t>       saved;
    bool                              unreadable_logged = false;
};

backlight::backlight(background_worker& worker, std::unique_ptr<backlight_device> device)
    : worker_(worker),
      panel_(std::make_shared<panel>(std::move(device))) {}

void backlight::dim() noexcept {
    send(true);
}

void backlight::restore() noexcept {
    send(false);
}

void backlight::send(bool dimmed) noexcept {
    bool queued = false;
    try {
        queued = worker_.post([target = panel_, dimmed]() noexcept {
            if (dimmed) {
                target->dim();
            } else {
                target->restore();
            }
            return background_worker::completion{};
        });
    } catch (const std::bad_alloc&) {
        queued = false;
    }
    if (!queued) {
        core::logging::error("The backlight change could not be queued");
    }
}

} // namespace privacy_screen::win::display
