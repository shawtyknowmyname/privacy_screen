// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

// Smoke test: pulls every public header into one translation unit so a
// missing include or circular dependency surfaces as a compile error.

#include "core/common/session_event.hpp"
#include "core/common/session_state.hpp"
#include "core/common/trigger.hpp"
#include "core/events/event_bus.hpp"
#include "core/policy/blackout_policy.hpp"
#include "core/session/blackout_session.hpp"
#include "core/session/session_state_machine.hpp"
#include "infra/config/config_store.hpp"
#include "platform/win/display/screen_controller.hpp"
#include "platform/win/hotkey/hotkey_service.hpp"
#include "platform/win/indicator/status_indicator.hpp"
#include "platform/win/notifier/notifier.hpp"
#include "platform/win/remote/remote_session_detector.hpp"
#include "platform/win/tray/tray_ui.hpp"

#include <gtest/gtest.h>

TEST(interfaces, translation_unit_compiles) {
    using namespace privacy_screen;

    static_assert(core::to_string(core::session_state::idle)      == "idle");
    static_assert(core::to_string(core::session_state::active)    == "active");
    static_assert(core::to_string(core::session_state::disarming) == "disarming");
    static_assert(core::to_string(core::trigger::hotkey)          == "hotkey");
    static_assert(core::to_string(core::trigger::panic)           == "panic");

    EXPECT_EQ(core::to_string(core::session_state::idle), "idle");
}
