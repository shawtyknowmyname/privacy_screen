// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/settings/registry_settings_store.hpp"

#include <windows.h>

#include <gtest/gtest.h>

#include <string>

namespace cfg = privacy_screen::win::settings;
using privacy_screen::core::operation_mode;

namespace {

/// Scratch subkey isolated from HKCU\Software\privacy_screen so the suite
/// cannot clobber a real user's settings.
constexpr wchar_t test_root[] = L"Software\\privacy_screen_test\\registry_settings_store_test";

/// Recursively deletes the scratch subkey; called around every test.
void purge_scratch_tree() noexcept {
    RegDeleteTreeW(HKEY_CURRENT_USER, test_root);
}

class registry_store : public ::testing::Test {
protected:
    void SetUp() override {
        purge_scratch_tree();
    }
    void TearDown() override {
        purge_scratch_tree();
    }
};

} // namespace

TEST_F(registry_store, defaults_on_fresh_registry) {
    cfg::registry_settings_store store(test_root);
    const auto                   s = store.load();

    EXPECT_EQ(s.mode, operation_mode::auto_remote);
    EXPECT_EQ(s.auto_detect.activate_delay_ms, 1500U);
    EXPECT_EQ(s.auto_detect.deactivate_delay_ms, 1500U);
    EXPECT_EQ(s.transitions.arming_ms, 300U);
    EXPECT_EQ(s.transitions.disarming_ms, 300U);
    EXPECT_TRUE(s.indicator.enabled);
}

TEST_F(registry_store, update_roundtrip_through_reload) {
    {
        cfg::registry_settings_store store(test_root);
        auto                         s    = store.load();
        s.mode                            = operation_mode::manual;
        s.auto_detect.activate_delay_ms   = 777;
        s.auto_detect.deactivate_delay_ms = 4242;
        s.transitions.arming_ms           = 111;
        s.transitions.disarming_ms        = 222;
        s.indicator.enabled               = false;
        s.auto_detect.processes           = {"alpha.exe", "beta.exe", "gamma.exe"};
        ASSERT_TRUE(store.save(s));
    }

    cfg::registry_settings_store reloaded(test_root);
    const auto                   s = reloaded.load();
    EXPECT_EQ(s.mode, operation_mode::manual);
    EXPECT_EQ(s.auto_detect.activate_delay_ms, 777U);
    EXPECT_EQ(s.auto_detect.deactivate_delay_ms, 4242U);
    EXPECT_EQ(s.transitions.arming_ms, 111U);
    EXPECT_EQ(s.transitions.disarming_ms, 222U);
    EXPECT_FALSE(s.indicator.enabled);
    ASSERT_EQ(s.auto_detect.processes.size(), 3U);
    EXPECT_EQ(s.auto_detect.processes[0], "alpha.exe");
    EXPECT_EQ(s.auto_detect.processes[1], "beta.exe");
    EXPECT_EQ(s.auto_detect.processes[2], "gamma.exe");
}

TEST_F(registry_store, mode_out_of_range_falls_back_to_default) {
    // Regression: a bogus Mode value must be rejected and the default used.
    HKEY key = nullptr;
    ASSERT_EQ(RegCreateKeyExW(HKEY_CURRENT_USER, test_root, 0, nullptr, REG_OPTION_NON_VOLATILE,
                              KEY_WRITE, nullptr, &key, nullptr),
              ERROR_SUCCESS);
    const DWORD bogus = 99;
    ASSERT_EQ(RegSetValueExW(key, L"Mode", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&bogus),
                             sizeof(bogus)),
              ERROR_SUCCESS);
    RegCloseKey(key);

    cfg::registry_settings_store store(test_root);
    EXPECT_EQ(store.load().mode, operation_mode::auto_remote);
}

TEST_F(registry_store, delays_past_the_limit_fall_back_to_their_defaults) {
    using privacy_screen::core::max_delay_ms;
    const privacy_screen::core::settings defaults{};

    cfg::registry_settings_store store(test_root);
    auto                         s    = store.load();
    s.transitions.arming_ms           = 0xFFFF'FFFF;
    s.transitions.disarming_ms        = max_delay_ms + 1;
    s.auto_detect.activate_delay_ms   = 400'000;
    s.auto_detect.deactivate_delay_ms = max_delay_ms;
    ASSERT_TRUE(store.save(s));

    cfg::registry_settings_store reloaded(test_root);
    const auto                   loaded = reloaded.load();
    EXPECT_EQ(loaded.transitions.arming_ms, defaults.transitions.arming_ms);
    EXPECT_EQ(loaded.transitions.disarming_ms, defaults.transitions.disarming_ms);
    EXPECT_EQ(loaded.auto_detect.activate_delay_ms, defaults.auto_detect.activate_delay_ms);
    EXPECT_EQ(loaded.auto_detect.deactivate_delay_ms, max_delay_ms);
}

TEST_F(registry_store, empty_processes_round_trips_cleanly) {
    cfg::registry_settings_store store(test_root);
    auto                         s = store.load();
    s.auto_detect.processes.clear();
    ASSERT_TRUE(store.save(s));

    cfg::registry_settings_store reloaded(test_root);
    EXPECT_TRUE(reloaded.load().auto_detect.processes.empty());
}

TEST_F(registry_store, unicode_process_names_round_trip) {
    cfg::registry_settings_store store(test_root);
    auto                         s = store.load();
    // UTF-8 bytes for Cyrillic "привет.exe" + one emoji
    s.auto_detect.processes = {
        "\xd0\xbf\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82.exe",
        "\xf0\x9f\x92\xbb.exe",
    };
    ASSERT_TRUE(store.save(s));

    cfg::registry_settings_store reloaded(test_root);
    const auto                   processes = reloaded.load().auto_detect.processes;
    ASSERT_EQ(processes.size(), 2U);
    EXPECT_EQ(processes[0], "\xd0\xbf\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82.exe");
    EXPECT_EQ(processes[1], "\xf0\x9f\x92\xbb.exe");
}
