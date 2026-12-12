add_executable(privacy_screen_tests
    core/blackout_policy_test.cpp
    core/logging_test.cpp
    core/presenter_test.cpp
    core/privacy_mode_controller_test.cpp
    core/remote_session_monitor_test.cpp
    core/remote_session_rules_test.cpp
    core/session_controller_test.cpp
    core/session_state_machine_test.cpp
    core/settings_service_test.cpp
    core/watchlist_test.cpp
    platform/common/background_worker_test.cpp
    platform/common/message_window_test.cpp
    platform/common/unicode_test.cpp
    platform/diagnostics/crash_dump_test.cpp
    platform/display/backlight_test.cpp
    platform/display/dwm_process_test.cpp
    platform/display/overlay_blackout_controller_test.cpp
    platform/hotkey/global_hotkey_service_test.cpp
    platform/indicator/status_badge_overlay_test.cpp
    platform/logging/file_log_sink_test.cpp
    platform/settings/registry_settings_store_test.cpp
    platform/settings/settings_dialog_test.cpp
    platform/startup/logon_task_autostart_test.cpp
    platform/startup/task_scheduler_test.cpp
    platform/system/os_events_test.cpp
    platform/system/system_probe_impl_test.cpp
    platform/tray/tray_ui_impl_test.cpp
)

# The dialog test needs the template, which the app otherwise embeds through its own resources.
target_sources(privacy_screen_tests PRIVATE
    ${PROJECT_SOURCE_DIR}/src/platform/win/settings/settings_dialog.rc
)
# Ninja may not see the template's include; src/CMakeLists.txt explains why.
set_source_files_properties(${PROJECT_SOURCE_DIR}/src/platform/win/settings/settings_dialog.rc
    PROPERTIES OBJECT_DEPENDS ${PROJECT_SOURCE_DIR}/src/platform/win/settings/settings_dialog_ids.h
)

target_include_directories(privacy_screen_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(privacy_screen_tests PRIVATE
    privacy_screen_platform
    privacy_screen_build_options
    GTest::gtest
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(privacy_screen_tests
    DISCOVERY_MODE    PRE_TEST
    DISCOVERY_TIMEOUT 60
)

# One stray include is enough to break the layer rules, so a test guards them.
add_test(NAME layering
    COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR}/src
            -P ${PROJECT_SOURCE_DIR}/cmake/check_layering.cmake
)
