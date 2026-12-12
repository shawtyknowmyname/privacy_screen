// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

// Entry point. Hidden message-only window, wndproc, pump, shutdown.

#include "app/composition_root.hpp"
#include "app/resource_ids.h"
#include "app/uiaccess_bootstrap.hpp"
#include "core/logging/log.hpp"
#include "platform/win/common/hresult.hpp"
#include "platform/win/diagnostics/crash_dump.hpp"
#include "platform/win/logging/file_log_sink.hpp"
#include "platform/win/system/system_info.hpp"
#include "product_info.h"

#include <windows.h>

#include <wil/resource.h>

#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace {

namespace logging = privacy_screen::core::logging;
namespace uiaccess = privacy_screen::app::uiaccess;
using privacy_screen::win::hresult_text;

constexpr wchar_t window_class_name[] = L"privacy_screen_message_window";
constexpr wchar_t window_title[]      = L"privacy_screen";

constexpr UINT_PTR tick_timer_id       = 1;
constexpr UINT     tick_interval_ms    = 100;

privacy_screen::app::composition_root* g_root = nullptr;

// Explorer broadcasts this after a restart or log-on; without re-issuing
// Shell_NotifyIcon(NIM_ADD) the tray icon stays missing for the session.
UINT g_taskbar_created_msg = 0;

LRESULT CALLBACK window_procedure(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (g_taskbar_created_msg != 0 && msg == g_taskbar_created_msg) {
        if (g_root != nullptr) {
            g_root->on_taskbar_created();
        }
        return 0;
    }

    switch (msg) {
        case privacy_screen::win::tray::tray_ui_impl::wm_tray_icon:
            if (g_root != nullptr) {
                g_root->on_tray_message(lparam);
            }
            return 0;

        case WM_COMMAND:
            if (g_root != nullptr && g_root->on_menu_command(LOWORD(wparam))) {
                return 0;
            }
            break;

        case WM_HOTKEY:
            if (g_root != nullptr) {
                g_root->on_hotkey(static_cast<std::uint16_t>(wparam));
            }
            return 0;

        case WM_TIMER:
            if (wparam == tick_timer_id && g_root != nullptr) {
                g_root->on_tick();
            }
            return 0;

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            if (g_root != nullptr) {
                g_root->shutdown();
            }
            KillTimer(hwnd, tick_timer_id);
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

bool register_window_class(HINSTANCE instance) {
    HICON app_icon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APPICON));
    if (app_icon == nullptr) {
        app_icon = LoadIconW(nullptr, IDI_APPLICATION);
    }

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = window_procedure;
    wc.hInstance     = instance;
    wc.hIcon         = app_icon;
    wc.hIconSm       = app_icon;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = window_class_name;
    return RegisterClassExW(&wc) != 0;
}

void show_already_running() {
    constexpr std::wstring_view name = PRIVACY_SCREEN_DISPLAY_NAME_W;

    const std::wstring text = std::format(
        L"{0} is already running.\n\n"
        L"Check the system tray for its icon. If the icon is missing, open Task Manager, end the "
        L"{0} process, then start again.",
        name);
    MessageBoxW(nullptr, text.c_str(), name.data(), MB_OK | MB_ICONINFORMATION);
}

// Without a log the app still has to run, so failures here are silent.
void start_logging(const std::filesystem::path& directory) noexcept {
    auto sink = privacy_screen::win::logging::file_log_sink::open(directory);
    if (!sink) {
        return;
    }
    logging::set_sink(std::move(*sink));
}

void log_startup(const uiaccess::bootstrap_report& bootstrap) noexcept {
    namespace system = privacy_screen::win::system;

    const auto os = system::query_os_version();
    logging::info("{} {} started on Windows {}.{}.{}, session {}, elevated: {}, UIAccess: {}",
                  PRIVACY_SCREEN_DISPLAY_NAME, PRIVACY_SCREEN_VERSION_STRING, os.major, os.minor,
                  os.build, system::current_session_id(), system::is_process_elevated(),
                  uiaccess::is_uiaccess_enabled());

    if (bootstrap.result == uiaccess::bootstrap_result::failed) {
        logging::warning("UIAccess unavailable ({}); system UI will draw above the overlay",
                         hresult_text{HRESULT_FROM_WIN32(bootstrap.win32_error)});
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    const auto log_directory = privacy_screen::win::logging::default_log_directory();
    if (log_directory) {
        privacy_screen::win::diagnostics::install_crash_handler(*log_directory);
    }

    // UIAccess puts the overlay in ZBID_UIACCESS so Alt+Tab, Win+Tab and
    // the Start Menu stay below it. `failed` is non-fatal.
    const auto bootstrap = uiaccess::prepare();
    if (bootstrap.result == uiaccess::bootstrap_result::restarted_with_uiaccess) {
        return 0;
    }

    // Per-session single-instance guard; `Local\` is session-scoped, so
    // RDP and fast-user-switching peers each get their own instance.
    wil::unique_mutex_nothrow instance_mutex;
    bool                      already_running = false;
    if (!instance_mutex.try_create(L"Local\\privacy_screen_singleton", 0, MUTEX_ALL_ACCESS,
                                   nullptr, &already_running)) {
        return 1;
    }
    if (already_running) {
        show_already_running();
        return 0;
    }

    // Started only now so that neither the process replaced by the UIAccess relaunch nor a
    // duplicate instance competes for the log file.
    if (log_directory) {
        start_logging(*log_directory);
    }
    log_startup(bootstrap);

    g_taskbar_created_msg = RegisterWindowMessageW(L"TaskbarCreated");

    if (!register_window_class(instance)) {
        logging::error("Window class registration failed ({})",
                       hresult_text{privacy_screen::win::last_error_hresult()});
        return 1;
    }

    // Top-level hidden window (never shown): message-only windows
    // (HWND_MESSAGE) do not receive the `TaskbarCreated` broadcast
    // that Explorer sends after a shell restart. WS_EX_TOOLWINDOW
    // keeps the hidden window out of Alt+Tab.
    HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW,
                                window_class_name,
                                window_title,
                                WS_POPUP,
                                0, 0, 0, 0,
                                nullptr,
                                nullptr,
                                instance,
                                nullptr);
    if (hwnd == nullptr) {
        logging::error("Main window creation failed ({})",
                       hresult_text{privacy_screen::win::last_error_hresult()});
        return 1;
    }

    privacy_screen::app::composition_root root(hwnd);
    g_root = &root;

    if (!root.bootstrap()) {
        logging::error("Startup aborted");
        g_root = nullptr;
        DestroyWindow(hwnd);
        return 1;
    }

    SetTimer(hwnd, tick_timer_id, tick_interval_ms, nullptr);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    g_root = nullptr;
    logging::info("Exited normally");
    return static_cast<int>(msg.wParam);
}
