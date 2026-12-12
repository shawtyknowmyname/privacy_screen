add_executable(privacy_screen_tests
    bootstrap_test.cpp
    interfaces_translation_test.cpp
    core/session_state_machine_test.cpp
    core/event_bus_test.cpp
    core/blackout_policy_test.cpp
    core/blackout_session_test.cpp
    platform/display/dwm_process_test.cpp
    platform/display/overlay_blackout_controller_test.cpp
    platform/remote/composite_detector_test.cpp
    platform/remote/anydesk_class_match_test.cpp
    platform/remote/rdp_session_detector_test.cpp
    platform/remote/rustdesk_state_decider_test.cpp
    platform/startup/autostart_task_test.cpp
    infra/registry_config_store_test.cpp
    # Platform / infra translation units that the tests cover. They
    # are also compiled into the main exe target; duplicating here
    # keeps the test target self-contained without pulling the whole
    # exe graph into a static library.
    ${CMAKE_SOURCE_DIR}/src/platform/win/display/dwm_process.cpp
    ${CMAKE_SOURCE_DIR}/src/platform/win/display/overlay_blackout_controller.cpp
    ${CMAKE_SOURCE_DIR}/src/platform/win/remote/composite_detector.cpp
    ${CMAKE_SOURCE_DIR}/src/platform/win/remote/rdp_session_detector.cpp
    ${CMAKE_SOURCE_DIR}/src/platform/win/startup/autostart_task.cpp
    ${CMAKE_SOURCE_DIR}/src/infra/config/registry_config_store.cpp
    ${CMAKE_SOURCE_DIR}/src/infra/config/registry_helpers.cpp
)

target_include_directories(privacy_screen_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(privacy_screen_tests PRIVATE
    privacy_screen_core
    GTest::gtest
    GTest::gtest_main
    advapi32    # registry functions used by registry_config_store
)

include(GoogleTest)
gtest_discover_tests(privacy_screen_tests
    DISCOVERY_MODE    PRE_TEST
    DISCOVERY_TIMEOUT 60
)
