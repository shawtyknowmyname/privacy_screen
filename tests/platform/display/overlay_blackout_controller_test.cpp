// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/overlay_blackout_controller.hpp"

#include "support/gui_resources.hpp"

#include <windows.h>

#include <gtest/gtest.h>

#include <vector>

namespace ps_display = privacy_screen::win::display;
using privacy_screen::tests::support::user_object_count;

namespace {

// Allocates menus until USER object creation fails, reproducing the state in
// which the overlay window cannot be created. Releases them on destruction so
// a failed assertion does not starve the tests that run after it.
class user_object_hog {
public:
    user_object_hog() {
        // Above the 18,000 maximum that USERProcessHandleQuota accepts.
        constexpr int k_attempt_limit = 20'000;
        menus_.reserve(k_attempt_limit);
        for (int i = 0; i < k_attempt_limit; ++i) {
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

} // namespace

// refresh() runs ten times a second while the screen is blanked, so any USER
// object it allocates per call exhausts the 10,000 per-process quota within
// minutes; after that window and menu creation fail across the whole app.
TEST(overlay_blackout_controller, refresh_keeps_user_object_count_flat) {
    ps_display::overlay_blackout_controller overlay;
    ASSERT_TRUE(overlay.blank_local());

    const DWORD before = user_object_count();
    for (int i = 0; i < 200; ++i) {
        overlay.refresh();
    }
    const DWORD after = user_object_count();

    overlay.restore_local();
    EXPECT_EQ(after, before);
}

TEST(overlay_blackout_controller, blank_restore_cycles_keep_user_object_count_flat) {
    ps_display::overlay_blackout_controller overlay;

    // The first window on a thread also creates its IME windows, which live
    // as long as the thread; measure from after that.
    ASSERT_TRUE(overlay.blank_local());
    overlay.restore_local();

    const DWORD before = user_object_count();
    for (int i = 0; i < 5; ++i) {
        ASSERT_TRUE(overlay.blank_local());
        overlay.restore_local();
    }
    EXPECT_EQ(user_object_count(), before);
}

TEST(overlay_blackout_controller, refresh_blanks_once_creation_succeeds) {
    ps_display::overlay_blackout_controller overlay;
    ASSERT_TRUE(overlay.blank_local());
    overlay.restore_local();
    const DWORD baseline = user_object_count();

    {
        const user_object_hog hog;
        if (!hog.exhausted()) {
            GTEST_SKIP() << "USER object creation never failed";
        }
        EXPECT_FALSE(overlay.blank_local());
        EXPECT_FALSE(overlay.is_blanked());

        overlay.refresh();
        EXPECT_FALSE(overlay.is_blanked());
    }

    overlay.refresh();
    EXPECT_TRUE(overlay.is_blanked());

    overlay.restore_local();
    EXPECT_EQ(user_object_count(), baseline);
}

TEST(overlay_blackout_controller, refresh_after_restore_does_not_blank) {
    ps_display::overlay_blackout_controller overlay;
    ASSERT_TRUE(overlay.blank_local());
    overlay.restore_local();

    overlay.refresh();
    EXPECT_FALSE(overlay.is_blanked());
}
