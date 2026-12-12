// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/overlay_blackout_controller.hpp"

#include <gtest/gtest.h>

#include <windows.h>

namespace ps_display = privacy_screen::win::display;

namespace {

DWORD user_objects() {
    return GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
}

} // namespace

// refresh() runs ten times a second while the screen is blanked, so any USER
// object it allocates per call exhausts the 10,000 per-process quota within
// minutes; after that window and menu creation fail across the whole app.
TEST(overlay_blackout_controller, refresh_keeps_user_object_count_flat) {
    ps_display::overlay_blackout_controller overlay;
    ASSERT_TRUE(overlay.blank_local());

    const DWORD before = user_objects();
    for (int i = 0; i < 200; ++i) {
        overlay.refresh();
    }
    const DWORD after = user_objects();

    overlay.restore_local();
    EXPECT_EQ(after, before);
}

TEST(overlay_blackout_controller, blank_restore_cycles_keep_user_object_count_flat) {
    ps_display::overlay_blackout_controller overlay;

    // The first window on a thread also creates its IME windows, which live
    // as long as the thread; measure from after that.
    ASSERT_TRUE(overlay.blank_local());
    overlay.restore_local();

    const DWORD before = user_objects();
    for (int i = 0; i < 5; ++i) {
        ASSERT_TRUE(overlay.blank_local());
        overlay.restore_local();
    }
    EXPECT_EQ(user_objects(), before);
}
