# Domain and session logic. Must stay free of Windows headers so it can be
# tested without a desktop session; the `layering` test enforces it.
add_library(privacy_screen_core STATIC
    core/control/privacy_mode_controller.cpp
    core/detection/remote_session_rules.cpp
    core/logging/log.cpp
    core/policy/blackout_policy.cpp
    core/presentation/presenter.cpp
    core/session/session_controller.cpp
    core/session/session_state_machine.cpp
)
target_include_directories(privacy_screen_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(privacy_screen_core PRIVATE privacy_screen_build_options)

# Win32 implementations of the interfaces the core and the app depend on.
add_library(privacy_screen_platform STATIC
    platform/win/common/message_window.cpp
    platform/win/common/unicode.cpp
    platform/win/common/window_class.cpp
    platform/win/diagnostics/crash_dump.cpp
    platform/win/display/brightness_controller.cpp
    platform/win/display/composite_blackout_controller.cpp
    platform/win/display/dwm_process.cpp
    platform/win/display/overlay_blackout_controller.cpp
    platform/win/hotkey/global_hotkey_service.cpp
    platform/win/indicator/status_badge_overlay.cpp
    platform/win/logging/file_log_sink.cpp
    platform/win/notifier/tray_notifier.cpp
    platform/win/remote/anydesk_session_detector.cpp
    platform/win/remote/composite_detector.cpp
    platform/win/remote/process_detector.cpp
    platform/win/remote/rdp_session_detector.cpp
    platform/win/remote/rustdesk_session_detector.cpp
    platform/win/remote/teamviewer_session_detector.cpp
    platform/win/settings/registry_helpers.cpp
    platform/win/settings/registry_settings_store.cpp
    platform/win/settings/settings_dialog.cpp
    platform/win/startup/autostart.cpp
    platform/win/system/os_events.cpp
    platform/win/system/session_processes.cpp
    platform/win/system/system_info.cpp
    platform/win/system/system_probe_impl.cpp
    platform/win/tray/tray_ui_impl.cpp
)
target_link_libraries(privacy_screen_platform
    PUBLIC
        privacy_screen_core
        WIL::WIL
    PRIVATE
        privacy_screen_build_options
        privacy_screen_product_info
        advapi32
        comctl32
        gdi32
        ole32
        oleaut32
        shell32
        user32
        wbemuuid
        wtsapi32
)

add_executable(privacy_screen WIN32
    app/main.cpp
    app/composition_root.cpp
    app/host_window.cpp
    app/uiaccess_bootstrap.cpp
    app/resource.rc
)
target_link_libraries(privacy_screen PRIVATE
    privacy_screen_platform
    privacy_screen_build_options
    privacy_screen_product_info
)

# resource.rc embeds the generated app.manifest itself; a linker-generated
# manifest would add a second RT_MANIFEST resource.
target_link_options(privacy_screen PRIVATE /MANIFEST:NO)
