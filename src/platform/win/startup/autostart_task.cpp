// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/startup/autostart_task.hpp"

#include <windows.h>
#include <comdef.h>
#include <sddl.h>
#include <taskschd.h>
#include <wrl/client.h>

#include <cstddef>
#include <memory>
#include <vector>

namespace privacy_screen::win::startup {

namespace {

using Microsoft::WRL::ComPtr;

// CoInitializeEx and CoUninitialize must pair. RPC_E_CHANGED_MODE means the
// thread already lives in another apartment, where COM works but this scope
// owes no CoUninitialize.
class com_scope {
public:
    com_scope() noexcept
        : result_(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)) {}

    com_scope(const com_scope&)            = delete;
    com_scope& operator=(const com_scope&) = delete;

    ~com_scope() {
        if (SUCCEEDED(result_)) {
            CoUninitialize();
        }
    }

    [[nodiscard]] bool usable() const noexcept {
        return SUCCEEDED(result_) || result_ == RPC_E_CHANGED_MODE;
    }

private:
    HRESULT result_;
};

std::wstring current_exe_path() {
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(),
                                           static_cast<DWORD>(buf.size()));
        if (n == 0) {
            return {};
        }
        if (n < buf.size()) {
            buf.resize(n);
            return buf;
        }
        buf.resize(buf.size() * 2);
        if (buf.size() > 32 * 1024U) {
            return {};
        }
    }
}

// The SID rather than the account name, which can change and would need
// escaping.
std::wstring current_user_sid() {
    HANDLE raw = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &raw)) {
        return {};
    }
    const std::unique_ptr<void, decltype(&CloseHandle)> token(raw,
                                                              &CloseHandle);

    DWORD size = 0;
    GetTokenInformation(raw, TokenUser, nullptr, 0, &size);
    if (size == 0) {
        return {};
    }
    std::vector<std::byte> buffer(size);
    if (!GetTokenInformation(raw, TokenUser, buffer.data(), size, &size)) {
        return {};
    }

    const auto* user = reinterpret_cast<const TOKEN_USER*>(buffer.data());
    wchar_t*    text = nullptr;
    if (!ConvertSidToStringSidW(user->User.Sid, &text)) {
        return {};
    }
    std::wstring sid(text);
    LocalFree(text);
    return sid;
}

ComPtr<ITaskFolder> open_root_folder() {
    ComPtr<ITaskService> service;
    if (FAILED(CoCreateInstance(__uuidof(TaskScheduler), nullptr,
                                CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&service)))) {
        return nullptr;
    }
    const _variant_t local;
    if (FAILED(service->Connect(local, local, local, local))) {
        return nullptr;
    }
    ComPtr<ITaskFolder> folder;
    if (FAILED(service->GetFolder(_bstr_t(L"\\"), &folder))) {
        return nullptr;
    }
    return folder;
}

} // namespace

std::wstring escape_xml(std::wstring_view text) {
    std::wstring out;
    out.reserve(text.size());
    for (const wchar_t c : text) {
        switch (c) {
            case L'&':
                out += L"&amp;";
                break;
            case L'<':
                out += L"&lt;";
                break;
            case L'>':
                out += L"&gt;";
                break;
            case L'"':
                out += L"&quot;";
                break;
            case L'\'':
                out += L"&apos;";
                break;
            default:
                out += c;
                break;
        }
    }
    return out;
}

std::wstring autostart_task_xml(std::wstring_view exe_path,
                                std::wstring_view user_sid) {
    const std::wstring user = escape_xml(user_sid);

    // Priority 4 is the highest level that still runs the process at normal
    // priority; the default 7 runs it below normal.
    std::wstring xml =
        L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>\n"
        L"<Task version=\"1.2\" "
        L"xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\n"
        L"  <RegistrationInfo>\n"
        L"    <Description>Starts Privacy Screen when you sign in.</Description>\n"
        L"  </RegistrationInfo>\n"
        L"  <Triggers>\n"
        L"    <LogonTrigger>\n"
        L"      <Enabled>true</Enabled>\n"
        L"      <UserId>";
    xml += user;
    xml += L"</UserId>\n"
           L"    </LogonTrigger>\n"
           L"  </Triggers>\n"
           L"  <Principals>\n"
           L"    <Principal id=\"Author\">\n"
           L"      <UserId>";
    xml += user;
    xml += L"</UserId>\n"
           L"      <LogonType>InteractiveToken</LogonType>\n"
           L"      <RunLevel>HighestAvailable</RunLevel>\n"
           L"    </Principal>\n"
           L"  </Principals>\n"
           L"  <Settings>\n"
           L"    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\n"
           L"    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>\n"
           L"    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>\n"
           L"    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>\n"
           L"    <Priority>4</Priority>\n"
           L"  </Settings>\n"
           L"  <Actions Context=\"Author\">\n"
           L"    <Exec>\n"
           L"      <Command>";
    xml += escape_xml(exe_path);
    xml += L"</Command>\n"
           L"    </Exec>\n"
           L"  </Actions>\n"
           L"</Task>\n";
    return xml;
}

bool register_autostart_task(std::wstring_view name) noexcept try {
    const std::wstring exe = current_exe_path();
    const std::wstring sid = current_user_sid();
    if (exe.empty() || sid.empty()) {
        return false;
    }

    const com_scope com;
    if (!com.usable()) {
        return false;
    }
    const auto folder = open_root_folder();
    if (!folder) {
        return false;
    }

    // The XML goes over as a string: a file in %TEMP% could be swapped by a
    // non-elevated process before Task Scheduler reads it, and the task runs
    // with highest privileges.
    const _variant_t         none;
    ComPtr<IRegisteredTask> task;
    return SUCCEEDED(folder->RegisterTask(
        _bstr_t(std::wstring(name).c_str()),
        _bstr_t(autostart_task_xml(exe, sid).c_str()), TASK_CREATE_OR_UPDATE,
        none, none, TASK_LOGON_INTERACTIVE_TOKEN, none, &task));
} catch (...) {
    return false;
}

bool autostart_task_exists(std::wstring_view name) noexcept try {
    const com_scope com;
    if (!com.usable()) {
        return false;
    }
    const auto folder = open_root_folder();
    if (!folder) {
        return false;
    }
    ComPtr<IRegisteredTask> task;
    return SUCCEEDED(
        folder->GetTask(_bstr_t(std::wstring(name).c_str()), &task));
} catch (...) {
    return false;
}

bool delete_autostart_task(std::wstring_view name) noexcept try {
    const com_scope com;
    if (!com.usable()) {
        return false;
    }
    const auto folder = open_root_folder();
    if (!folder) {
        return false;
    }
    const HRESULT hr =
        folder->DeleteTask(_bstr_t(std::wstring(name).c_str()), 0);
    return SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
} catch (...) {
    return false;
}

} // namespace privacy_screen::win::startup
