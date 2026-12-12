// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/overlay_blackout_controller.hpp"

#include "support/gui_resources.hpp"

#include <windows.h>

#include <gtest/gtest.h>

namespace ps_display = privacy_screen::win::display;
using privacy_screen::tests::support::user_object_count;
using privacy_screen::tests::support::user_object_hog;

// `cover()` runs ten times a second while the screen is blanked, so any USER object it allocates
// per call exhausts the 10,000 per-process quota within minutes; after that window and menu
// creation fail across the whole app.
TEST(overlay_blackout_controller, covering_again_keeps_user_object_count_flat) {
    ps_display::overlay_blackout_controller overlay;
    ASSERT_TRUE(overlay.cover().covered);

    const DWORD before = user_object_count();
    for (int i = 0; i < 200; ++i) {
        overlay.cover();
    }
    const DWORD after = user_object_count();

    overlay.uncover();
    EXPECT_EQ(after, before);
}

TEST(overlay_blackout_controller, cover_uncover_cycles_keep_user_object_count_flat) {
    ps_display::overlay_blackout_controller overlay;

    // The first window on a thread also creates its IME windows, which live as long as the
    // thread; measure from after that.
    ASSERT_TRUE(overlay.cover().covered);
    overlay.uncover();

    const DWORD before = user_object_count();
    for (int i = 0; i < 5; ++i) {
        ASSERT_TRUE(overlay.cover().covered);
        overlay.uncover();
    }
    EXPECT_EQ(user_object_count(), before);
}

TEST(overlay_blackout_controller, covers_once_creation_succeeds) {
    ps_display::overlay_blackout_controller overlay;
    ASSERT_TRUE(overlay.cover().covered);
    overlay.uncover();
    const DWORD baseline = user_object_count();

    {
        const user_object_hog hog;
        if (!hog.exhausted()) {
            GTEST_SKIP() << "USER object creation never failed";
        }
        EXPECT_FALSE(overlay.cover().covered);
        EXPECT_FALSE(overlay.cover().covered);
    }

    EXPECT_TRUE(overlay.cover().covered);

    overlay.uncover();
    EXPECT_EQ(user_object_count(), baseline);
}

TEST(overlay_blackout_controller, reports_the_capture_exclusion) {
    ps_display::overlay_blackout_controller overlay;
    const auto                              report = overlay.cover();
    overlay.uncover();

    // `WDA_EXCLUDEFROMCAPTURE` needs Windows 10 2004, which every supported system has.
    EXPECT_TRUE(report.covered);
    EXPECT_TRUE(report.capture_excluded);
}
