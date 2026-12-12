add_executable(privacy_screen_tests
    bootstrap_test.cpp
    interfaces_translation_test.cpp
    core/session_state_machine_test.cpp
    core/event_bus_test.cpp
    core/blackout_policy_test.cpp
    core/blackout_session_test.cpp
    core/logging_test.cpp
    platform/diagnostics/crash_dump_test.cpp
    platform/display/dwm_process_test.cpp
    platform/display/overlay_blackout_controller_test.cpp
    platform/logging/file_log_sink_test.cpp
    platform/remote/composite_detector_test.cpp
    platform/remote/anydesk_class_match_test.cpp
    platform/remote/rdp_session_detector_test.cpp
    platform/remote/rustdesk_state_decider_test.cpp
    infra/registry_config_store_test.cpp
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
