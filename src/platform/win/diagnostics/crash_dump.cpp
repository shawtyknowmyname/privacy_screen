// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/diagnostics/crash_dump.hpp"

#include "core/logging/log.hpp"
#include "platform/win/common/hresult.hpp"

#include <windows.h>
#include <dbghelp.h>

#include <wil/resource.h>

#include <array>
#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cwchar>

namespace privacy_screen::win::diagnostics {

namespace {

using write_dump_function = decltype(&MiniDumpWriteDump);

constexpr auto dump_type = static_cast<MINIDUMP_TYPE>(
    MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules);

// Bounded so that a dump that hangs still lets the process die and autostart bring it back.
constexpr DWORD dump_timeout_ms = 30'000;

struct crash_details {
    EXCEPTION_POINTERS* exception = nullptr;
    DWORD               thread_id = 0;
};

// The crash path runs in a process that is already broken, so everything it touches lives in
// static storage prepared by `install_crash_handler` instead of being allocated at crash time.
std::array<wchar_t, MAX_PATH> crash_directory{};
std::atomic_flag              crash_reported;
crash_details                 pending_crash;

// System32 only: the process runs elevated and must not load a dbghelp.dll planted next to the
// exe. The module is never freed.
write_dump_function load_write_dump() noexcept {
    const HMODULE dbghelp = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (dbghelp == nullptr) {
        return nullptr;
    }
    return reinterpret_cast<write_dump_function>(GetProcAddress(dbghelp, "MiniDumpWriteDump"));
}

write_dump_function write_dump() noexcept {
    static const write_dump_function function = load_write_dump();
    return function;
}

// `MiniDumpWriteDump` documents its last error as an `HRESULT`, yet some failures leave a plain
// Win32 code.
HRESULT write_dump_failure() noexcept {
    const DWORD code = GetLastError();
    if (code == ERROR_SUCCESS) {
        return E_FAIL;
    }
    const auto as_hresult = static_cast<HRESULT>(code);
    return FAILED(as_hresult) ? as_hresult : HRESULT_FROM_WIN32(code);
}

HRESULT write_dump_file(const wchar_t* path, EXCEPTION_POINTERS* exception,
                        DWORD thread_id) noexcept {
    const auto write = write_dump();
    if (write == nullptr) {
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
    }

    wil::unique_hfile file(CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                       FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file) {
        return last_error_hresult();
    }

    MINIDUMP_EXCEPTION_INFORMATION exception_info{
        .ThreadId = thread_id, .ExceptionPointers = exception, .ClientPointers = FALSE};
    if (write(GetCurrentProcess(), GetCurrentProcessId(), file.get(), dump_type,
              exception != nullptr ? &exception_info : nullptr, nullptr, nullptr)
        != 0) {
        return S_OK;
    }

    const HRESULT error = write_dump_failure();
    file.reset();
    DeleteFileW(path);
    return error;
}

DWORD WINAPI write_crash_dump(void*) {
    SYSTEMTIME now{};
    GetLocalTime(&now);

    std::array<wchar_t, MAX_PATH + 64> path{};
    if (swprintf_s(path.data(), path.size(),
                   L"%ls\\privacy_screen_%04u%02u%02u_%02u%02u%02u_%lu.dmp", crash_directory.data(),
                   now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond,
                   GetCurrentProcessId())
        < 0) {
        return 1;
    }
    const HRESULT result =
        write_dump_file(path.data(), pending_crash.exception, pending_crash.thread_id);

    // Logged only once the dump is safe on disk: logging allocates, and the heap may be corrupt.
    if (pending_crash.exception != nullptr) {
        core::logging::error(
            "Unhandled exception {:#010x}",
            static_cast<std::uint32_t>(pending_crash.exception->ExceptionRecord->ExceptionCode));
    } else {
        core::logging::error("Aborted by the C++ runtime");
    }
    if (SUCCEEDED(result)) {
        core::logging::info("Minidump written next to this log");
    } else {
        core::logging::error("Minidump could not be written ({})", hresult_text{result});
    }
    return SUCCEEDED(result) ? 0 : 1;
}

void report_crash(EXCEPTION_POINTERS* exception) noexcept {
    if (crash_reported.test_and_set()) {
        return;
    }
    pending_crash = {.exception = exception, .thread_id = GetCurrentThreadId()};

    // A new thread starts with a full stack; the faulting one may have just overflowed its own.
    const wil::unique_handle thread(
        CreateThread(nullptr, 0, write_crash_dump, nullptr, 0, nullptr));
    if (thread) {
        WaitForSingleObject(thread.get(), dump_timeout_ms);
    }
}

LONG WINAPI on_unhandled_exception(EXCEPTION_POINTERS* exception) {
    report_crash(exception);
    return EXCEPTION_CONTINUE_SEARCH;
}

// `std::terminate` ends in `abort`, which raises SIGABRT. Unlike `std::set_terminate`, whose
// handler the CRT keeps per thread, the SIGABRT handler covers every thread.
void __cdecl on_abort(int) {
    report_crash(nullptr);
}

void __cdecl on_invalid_parameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int,
                                  std::uintptr_t) {
    report_crash(nullptr);
    std::abort();
}

void __cdecl on_pure_call() {
    report_crash(nullptr);
    std::abort();
}

} // namespace

std::expected<void, HRESULT> write_minidump(const std::filesystem::path& path,
                                            EXCEPTION_POINTERS*          exception,
                                            DWORD                        thread_id) noexcept {
    const HRESULT result = write_dump_file(path.c_str(), exception, thread_id);
    if (FAILED(result)) {
        return std::unexpected(result);
    }
    return {};
}

void install_crash_handler(const std::filesystem::path& directory) noexcept {
    const auto& native = directory.native();
    if (native.empty() || native.size() >= crash_directory.size()) {
        return;
    }
    native.copy(crash_directory.data(), native.size());
    crash_directory[native.size()] = L'\0';

    // Loading a library from inside a crashing process can deadlock on the loader lock.
    (void)write_dump();

    SetUnhandledExceptionFilter(on_unhandled_exception);
    std::signal(SIGABRT, on_abort);
    _set_invalid_parameter_handler(on_invalid_parameter);
    _set_purecall_handler(on_pure_call);
}

} // namespace privacy_screen::win::diagnostics
