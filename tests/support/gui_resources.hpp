// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <vector>

namespace privacy_screen::tests::support {

/// USER objects (windows, menus, hooks...) the test process currently holds. A count that grows
/// across repeated create and destroy cycles means a leak.
inline DWORD user_object_count() noexcept {
    return GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
}

/// GDI objects (DCs, bitmaps, fonts, brushes, pens...) the test process currently holds.
inline DWORD gdi_object_count() noexcept {
    return GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
}

/// Allocates menus until USER object creation fails, reproducing the state in which no window can
/// be created. Releases them on destruction so a failed assertion does not starve the tests that
/// run after it.
class user_object_hog {
public:
    user_object_hog() {
        // Above the 18,000 maximum that USERProcessHandleQuota accepts.
        constexpr int attempt_limit = 20'000;
        menus_.reserve(attempt_limit);
        for (int i = 0; i < attempt_limit; ++i) {
            const HMENU menu = CreatePopupMenu();
            if (menu == nullptr) {
                exhausted_ = true;
                break;
            }
            menus_.push_back(menu);
        }
    }

    ~user_object_hog() {
        for (const HMENU menu : menus_) {
            DestroyMenu(menu);
        }
    }

    user_object_hog(const user_object_hog&)            = delete;
    user_object_hog(user_object_hog&&)                 = delete;
    user_object_hog& operator=(const user_object_hog&) = delete;
    user_object_hog& operator=(user_object_hog&&)      = delete;

    [[nodiscard]] bool exhausted() const noexcept {
        return exhausted_;
    }

private:
    std::vector<HMENU> menus_;
    bool               exhausted_ = false;
};

} // namespace privacy_screen::tests::support
