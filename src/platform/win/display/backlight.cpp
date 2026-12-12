// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/backlight.hpp"

#include "core/logging/log.hpp"
#include "platform/win/common/hresult.hpp"

#include <windows.h>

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

constexpr wchar_t marker_value[] = L"BacklightLevel";

// The level to restore, kept in the registry for as long as the backlight is dimmed. A process
// that crashes or is ended cannot restore it, so the next start does.
class recovery_marker {
public:
    explicit recovery_marker(std::wstring key) noexcept
        : key_(std::move(key)) {}

    [[nodiscard]] std::optional<std::uint8_t> read() const noexcept {
        DWORD value = 0;
        DWORD size  = sizeof(value);
        if (RegGetValueW(HKEY_CURRENT_USER, key_.c_str(), marker_value, RRF_RT_REG_DWORD, nullptr,
                         &value, &size)
                != ERROR_SUCCESS
            || value == 0 || value > 100) {
            return std::nullopt;
        }
        return static_cast<std::uint8_t>(value);
    }

    void write(std::uint8_t level) const noexcept {
        const DWORD   value  = level;
        const LSTATUS status = RegSetKeyValueW(HKEY_CURRENT_USER, key_.c_str(), marker_value,
                                               REG_DWORD, &value, sizeof(value));
        if (status != ERROR_SUCCESS) {
            core::logging::warning("The backlight level could not be recorded ({}); a crash "
                                   "while dimmed would leave the screen dark",
                                   hresult_text{HRESULT_FROM_WIN32(status)});
        }
    }

    void clear() const noexcept {
        const LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, key_.c_str(), marker_value);
        if (status != ERROR_SUCCESS && status != ERROR_FILE_NOT_FOUND) {
            core::logging::warning("The recorded backlight level could not be removed ({})",
                                   hresult_text{HRESULT_FROM_WIN32(status)});
        }
    }

private:
    std::wstring key_;
};

} // namespace

// Used only by jobs on the worker, which run one at a time.
struct backlight::panel {
    panel(std::unique_ptr<backlight_device> source, std::wstring recovery_key) noexcept
        : device(std::move(source)),
          marker(std::move(recovery_key)) {}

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
        marker.write(*saved);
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
                marker.clear();
                return;
            }
            if (attempt == restore_attempts) {
                break;
            }
            std::this_thread::sleep_for(restore_retry_delay);
        }
        core::logging::error("The backlight could not be restored to {}%", *saved);
    }

    void recover() noexcept {
        const auto recorded = marker.read();
        if (!recorded) {
            return;
        }
        const auto level = device->level();
        if (!level) {
            core::logging::warning("The backlight an earlier run left dimmed cannot be read now; "
                                   "the next start tries again");
            return;
        }
        // Someone already turned it up, and that level is the one to keep.
        if (*level > 0) {
            marker.clear();
            return;
        }
        if (!device->set_level(*recorded)) {
            core::logging::error("The backlight an earlier run left dimmed could not be restored "
                                 "to {}%",
                                 *recorded);
            return;
        }
        core::logging::warning("Restored the backlight to {}%; an earlier run left it dimmed",
                               *recorded);
        marker.clear();
    }

    std::unique_ptr<backlight_device> device;
    recovery_marker                   marker;
    std::optional<std::uint8_t>       saved;
    bool                              unreadable_logged = false;
};

backlight::backlight(background_worker& worker, std::unique_ptr<backlight_device> device,
                     std::wstring recovery_key)
    : worker_(worker),
      panel_(std::make_shared<panel>(std::move(device), std::move(recovery_key))) {}

void backlight::dim() noexcept {
    send(request::dim);
}

void backlight::restore() noexcept {
    send(request::restore);
}

void backlight::recover_from_unclean_exit() noexcept {
    send(request::recover);
}

void backlight::send(request what) noexcept {
    bool queued = false;
    try {
        queued = worker_.post([target = panel_, what]() noexcept {
            switch (what) {
                case request::dim:
                    target->dim();
                    break;
                case request::restore:
                    target->restore();
                    break;
                case request::recover:
                    target->recover();
                    break;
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
