// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/startup/task_scheduler.hpp"

#include "platform/win/common/hresult.hpp"

#include <windows.h>
#include <oleauto.h>
#include <sddl.h>
#include <taskschd.h>

#include <wil/com.h>
#include <wil/resource.h>
#include <wil/token_helpers.h>

#include <format>
#include <new>

namespace privacy_screen::win::startup {

namespace {

bool is_missing(HRESULT result) noexcept {
    return result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

wil::unique_bstr make_bstr(std::wstring_view text) noexcept {
    return wil::unique_bstr(SysAllocStringLen(text.data(), static_cast<UINT>(text.size())));
}

std::expected<wil::com_ptr_nothrow<ITaskFolder>, HRESULT> open_root_folder() noexcept {
    wil::com_ptr_nothrow<ITaskService> service;
    HRESULT result = CoCreateInstance(__uuidof(TaskScheduler), nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(service.put()));
    if (FAILED(result)) {
        return std::unexpected(result);
    }
    // Empty arguments connect to this computer as the calling user.
    const VARIANT local{};
    result = service->Connect(local, local, local, local);
    if (FAILED(result)) {
        return std::unexpected(result);
    }
    const auto root = wil::make_bstr_nothrow(L"\\");
    if (!root) {
        return std::unexpected(E_OUTOFMEMORY);
    }
    wil::com_ptr_nothrow<ITaskFolder> folder;
    result = service->GetFolder(root.get(), folder.put());
    if (FAILED(result)) {
        return std::unexpected(result);
    }
    return folder;
}

// The SID rather than the account name, which can change and would need escaping.
std::expected<wil::unique_hlocal_string, HRESULT> current_user_sid() noexcept {
    wil::unique_tokeninfo_ptr<TOKEN_USER> user;
    if (const HRESULT result = wil::get_token_information_nothrow(user, GetCurrentProcessToken());
        FAILED(result)) {
        return std::unexpected(result);
    }
    wil::unique_hlocal_string sid;
    if (ConvertSidToStringSidW(user->User.Sid, sid.put()) == 0) {
        return std::unexpected(last_error_hresult());
    }
    return sid;
}

std::expected<std::wstring, HRESULT> first_program(IRegisteredTask& task) noexcept {
    wil::com_ptr_nothrow<ITaskDefinition>   definition;
    wil::com_ptr_nothrow<IActionCollection> actions;
    LONG                                    count  = 0;
    HRESULT                                 result = task.get_Definition(definition.put());
    if (SUCCEEDED(result)) {
        result = definition->get_Actions(actions.put());
    }
    if (SUCCEEDED(result)) {
        result = actions->get_Count(&count);
    }
    if (FAILED(result)) {
        return std::unexpected(result);
    }
    if (count < 1) {
        return std::wstring{};
    }

    // The collection counts from 1.
    wil::com_ptr_nothrow<IAction> action;
    result = actions->get_Item(1, action.put());
    if (FAILED(result)) {
        return std::unexpected(result);
    }
    const auto exec = action.try_query<IExecAction>();
    if (!exec) {
        return std::wstring{};
    }
    wil::unique_bstr path;
    result = exec->get_Path(path.put());
    if (FAILED(result)) {
        return std::unexpected(result);
    }
    try {
        return std::wstring(unquoted({path.get(), SysStringLen(path.get())}));
    } catch (const std::bad_alloc&) {
        return std::unexpected(E_OUTOFMEMORY);
    }
}

} // namespace

std::expected<std::optional<std::wstring>, HRESULT>
task_scheduler::program(std::wstring_view name) noexcept {
    const auto task_name = make_bstr(name);
    if (!task_name) {
        return std::unexpected(E_OUTOFMEMORY);
    }
    const auto folder = open_root_folder();
    if (!folder) {
        return std::unexpected(folder.error());
    }

    wil::com_ptr_nothrow<IRegisteredTask> task;
    const HRESULT                         result = (*folder)->GetTask(task_name.get(), task.put());
    if (is_missing(result)) {
        return std::optional<std::wstring>{};
    }
    if (FAILED(result)) {
        return std::unexpected(result);
    }
    return first_program(*task);
}

std::expected<void, HRESULT> task_scheduler::register_task(std::wstring_view name,
                                                           std::wstring_view program) noexcept {
    const auto sid = current_user_sid();
    if (!sid) {
        return std::unexpected(sid.error());
    }
    wil::unique_bstr definition;
    try {
        definition = make_bstr(logon_task_xml(program, sid->get()));
    } catch (const std::bad_alloc&) {
        return std::unexpected(E_OUTOFMEMORY);
    }
    const auto task_name = make_bstr(name);
    if (!definition || !task_name) {
        return std::unexpected(E_OUTOFMEMORY);
    }
    const auto folder = open_root_folder();
    if (!folder) {
        return std::unexpected(folder.error());
    }

    // The definition goes over as a string: a file in %TEMP% could be swapped by a non-elevated
    // process before Task Scheduler reads it, and the task runs with highest privileges.
    const VARIANT                         none{};
    wil::com_ptr_nothrow<IRegisteredTask> task;
    const HRESULT                         result =
        (*folder)->RegisterTask(task_name.get(), definition.get(), TASK_CREATE_OR_UPDATE, none,
                                none, TASK_LOGON_INTERACTIVE_TOKEN, none, task.put());
    if (FAILED(result)) {
        return std::unexpected(result);
    }
    return {};
}

std::expected<void, HRESULT> task_scheduler::delete_task(std::wstring_view name) noexcept {
    const auto task_name = make_bstr(name);
    if (!task_name) {
        return std::unexpected(E_OUTOFMEMORY);
    }
    const auto folder = open_root_folder();
    if (!folder) {
        return std::unexpected(folder.error());
    }
    const HRESULT result = (*folder)->DeleteTask(task_name.get(), 0);
    if (FAILED(result) && !is_missing(result)) {
        return std::unexpected(result);
    }
    return {};
}

std::wstring logon_task_xml(std::wstring_view program, std::wstring_view user_sid) {
    // Priority 4 is the highest level that still runs the process at normal priority; the default
    // 7 runs it below normal.
    return std::format(LR"(<?xml version="1.0" encoding="UTF-16"?>
<Task version="1.2" xmlns="http://schemas.microsoft.com/windows/2004/02/mit/task">
  <RegistrationInfo>
    <Description>Starts Privacy Screen when you sign in.</Description>
  </RegistrationInfo>
  <Triggers>
    <LogonTrigger>
      <Enabled>true</Enabled>
      <UserId>{0}</UserId>
    </LogonTrigger>
  </Triggers>
  <Principals>
    <Principal id="Author">
      <UserId>{0}</UserId>
      <LogonType>InteractiveToken</LogonType>
      <RunLevel>HighestAvailable</RunLevel>
    </Principal>
  </Principals>
  <Settings>
    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>
    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>
    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>
    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>
    <Priority>4</Priority>
  </Settings>
  <Actions Context="Author">
    <Exec>
      <Command>{1}</Command>
    </Exec>
  </Actions>
</Task>
)",
                       escape_xml(user_sid), escape_xml(program));
}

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

std::wstring_view unquoted(std::wstring_view command) noexcept {
    if (command.size() >= 2 && command.front() == L'"' && command.back() == L'"') {
        return command.substr(1, command.size() - 2);
    }
    return command;
}

} // namespace privacy_screen::win::startup
