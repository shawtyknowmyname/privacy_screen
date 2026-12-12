# Core layer. Pure C++, no WinAPI. Consumers (main exe, tests) link
# against this and inherit the src/ include root and third-party
# deps.
add_library(privacy_screen_core STATIC
    core/events/event_bus.cpp
    core/policy/blackout_policy.cpp
    core/session/blackout_session.cpp
    core/session/session_state_machine.cpp
)
target_include_directories(privacy_screen_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(privacy_screen WIN32
    app/main.cpp
    app/composition_root.cpp
    app/uiaccess_bootstrap.cpp
    app/resource.rc
    infra/config/registry_config_store.cpp
    infra/config/registry_helpers.cpp
    platform/win/display/brightness_controller.cpp
    platform/win/display/composite_blackout_controller.cpp
    platform/win/display/dwm_process.cpp
    platform/win/display/overlay_blackout_controller.cpp
    platform/win/hotkey/global_hotkey_service.cpp
    platform/win/indicator/status_badge_overlay.cpp
    platform/win/notifier/tray_notifier.cpp
    platform/win/remote/anydesk_session_detector.cpp
    platform/win/remote/composite_detector.cpp
    platform/win/remote/process_detector.cpp
    platform/win/remote/rdp_session_detector.cpp
    platform/win/remote/rustdesk_session_detector.cpp
    platform/win/remote/teamviewer_session_detector.cpp
    platform/win/settings/settings_dialog.cpp
    platform/win/startup/autostart.cpp
    platform/win/startup/autostart_task.cpp
    platform/win/tray/tray_ui_impl.cpp
)

target_link_libraries(privacy_screen PRIVATE
    privacy_screen_core
    wbemuuid    # WMI (brightness via COM)
)

# The manifest is embedded explicitly via app/resource.rc (CREATEPROCESS_MANIFEST_RESOURCE_ID).
# Disable the linker's auto-generated manifest to avoid a duplicate RT_MANIFEST resource.
if(MSVC)
    target_link_options(privacy_screen PRIVATE "/MANIFEST:NO")
endif()

set_target_properties(privacy_screen PROPERTIES
    OUTPUT_NAME "privacy_screen"
    VS_DPI_AWARE "PerMonitor"
)
