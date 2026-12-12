// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "app/composition_root.hpp"
#include "app/host_window.hpp"
#include "app/resource_ids.h"
#include "app/uiaccess_bootstrap.hpp"
#include "core/logging/log.hpp"
#include "platform/win/common/background_worker.hpp"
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

namespace app      = privacy_screen::app;
namespace logging  = privacy_screen::core::logging;
namespace uiaccess = privacy_screen::app::uiaccess;
using privacy_screen::win::hresult_text;

HICON load_app_icon(HINSTANCE instance) noexcept {
    const HICON icon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APPICON));
    return icon != nullptr ? icon : LoadIconW(nullptr, IDI_APPLICATION);
}

int run_message_loop(app::composition_root& root) noexcept {
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (root.translate_dialog_message(message)) {
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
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

    // UIAccess places the overlay in the `ZBID_UIACCESS` band, above Alt+Tab, Task View and the
    // Start menu. Without it the app still works, only with that system UI drawn on top.
    const auto bootstrap = uiaccess::prepare();
    if (bootstrap.result == uiaccess::bootstrap_result::restarted_with_uiaccess) {
        return 0;
    }

    // `Local\` names are per session, so every Remote Desktop or fast-user-switching session runs
    // its own instance.
    wil::unique_mutex_nothrow instance_mutex;
    bool                      already_running = false;
    if (!instance_mutex.try_create(L"Local\\privacy_screen_singleton", 0, MUTEX_ALL_ACCESS, nullptr,
                                   &already_running)) {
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

    const HICON app_icon = load_app_icon(instance);
    auto        created  = app::host_window::create(app_icon);
    if (!created) {
        logging::error("Main window creation failed ({})", hresult_text{created.error()});
        return 1;
    }
    app::host_window& host = **created;

    auto worker = privacy_screen::win::background_worker::start(
        {.notify_window  = host.handle(),
         .notify_message = app::host_window::worker_results_message});
    if (!worker) {
        logging::error("Background worker could not be started ({})", hresult_text{worker.error()});
        return 1;
    }

    app::composition_root root(host.handle(), app_icon, **worker);
    host.attach(root);
    root.bootstrap();
    if (!host.start_ticking()) {
        logging::error("Tick timer could not be started ({})",
                       hresult_text{privacy_screen::win::last_error_hresult()});
        return 1;
    }

    const int exit_code = run_message_loop(root);
    logging::info("Exited normally");
    return exit_code;
}
