// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/startup/autostart_task.hpp"

#include <gtest/gtest.h>

#include <windows.h>
#include <comdef.h>
#include <taskschd.h>
#include <wrl/client.h>

#include <string>

namespace ps_startup = privacy_screen::win::startup;

using Microsoft::WRL::ComPtr;

namespace {

constexpr wchar_t test_task_name[] = L"privacy_screen_autostart_test";

bool contains(const std::wstring& text, const wchar_t* part) {
    return text.find(part) != std::wstring::npos;
}

bool is_elevated() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }
    TOKEN_ELEVATION elevation{};
    DWORD           size = 0;
    const BOOL      ok   = GetTokenInformation(token, TokenElevation, &elevation,
                                               sizeof(elevation), &size);
    CloseHandle(token);
    return ok != 0 && elevation.TokenIsElevated != 0;
}

std::wstring exe_path() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return path;
}

// Reads back what Task Scheduler stored, rather than trusting the XML that
// was sent.
class registered_task {
public:
    explicit registered_task(const wchar_t* name) {
        ComPtr<ITaskService> service;
        if (FAILED(CoCreateInstance(__uuidof(TaskScheduler), nullptr,
                                    CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&service)))) {
            return;
        }
        const _variant_t local;
        ComPtr<ITaskFolder> folder;
        ComPtr<IRegisteredTask> task;
        if (FAILED(service->Connect(local, local, local, local))
            || FAILED(service->GetFolder(_bstr_t(L"\\"), &folder))
            || FAILED(folder->GetTask(_bstr_t(name), &task))) {
            return;
        }
        task->get_Definition(&definition_);
    }

    [[nodiscard]] bool found() const { return definition_ != nullptr; }

    [[nodiscard]] ComPtr<ITaskSettings> settings() const {
        ComPtr<ITaskSettings> settings;
        definition_->get_Settings(&settings);
        return settings;
    }

    [[nodiscard]] ComPtr<IPrincipal> principal() const {
        ComPtr<IPrincipal> principal;
        definition_->get_Principal(&principal);
        return principal;
    }

    [[nodiscard]] TASK_TRIGGER_TYPE2 first_trigger_type() const {
        ComPtr<ITriggerCollection> triggers;
        ComPtr<ITrigger>           trigger;
        TASK_TRIGGER_TYPE2         type = TASK_TRIGGER_EVENT;
        if (SUCCEEDED(definition_->get_Triggers(&triggers))
            && SUCCEEDED(triggers->get_Item(1, &trigger))) {
            trigger->get_Type(&type);
        }
        return type;
    }

    [[nodiscard]] std::wstring first_action_path() const {
        ComPtr<IActionCollection> actions;
        ComPtr<IAction>           action;
        ComPtr<IExecAction>       exec;
        BSTR                      path = nullptr;
        if (FAILED(definition_->get_Actions(&actions))
            || FAILED(actions->get_Item(1, &action)) || FAILED(action.As(&exec))
            || FAILED(exec->get_Path(&path))) {
            return {};
        }
        std::wstring result(path, SysStringLen(path));
        SysFreeString(path);
        return result;
    }

private:
    ComPtr<ITaskDefinition> definition_;
};

class com_apartment {
public:
    com_apartment() { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); }
    com_apartment(const com_apartment&)            = delete;
    com_apartment& operator=(const com_apartment&) = delete;
    ~com_apartment() { CoUninitialize(); }
};

} // namespace

TEST(autostart_task, escapes_the_characters_xml_reserves) {
    EXPECT_EQ(ps_startup::escape_xml(L"a&b<c>d\"e'f"),
              L"a&amp;b&lt;c&gt;d&quot;e&apos;f");
    EXPECT_EQ(ps_startup::escape_xml(L"C:\\Apps\\Privacy Screen\\x.exe"),
              L"C:\\Apps\\Privacy Screen\\x.exe");
}

// The defaults stop the task on battery power and after three days, which
// ends the app in the middle of a session.
TEST(autostart_task, keeps_running_on_battery_and_without_a_time_limit) {
    const auto xml = ps_startup::autostart_task_xml(L"C:\\x.exe", L"S-1-5-21-1");

    EXPECT_TRUE(contains(
        xml, L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"));
    EXPECT_TRUE(
        contains(xml, L"<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"));
    EXPECT_TRUE(contains(xml, L"<ExecutionTimeLimit>PT0S</ExecutionTimeLimit>"));
    EXPECT_TRUE(contains(xml, L"<Priority>4</Priority>"));
}

TEST(autostart_task, starts_the_exe_elevated_when_the_user_signs_in) {
    const auto xml = ps_startup::autostart_task_xml(L"C:\\Tools & Apps\\x.exe",
                                                    L"S-1-5-21-1");

    EXPECT_TRUE(contains(xml, L"<LogonTrigger>"));
    EXPECT_TRUE(contains(xml, L"<UserId>S-1-5-21-1</UserId>"));
    EXPECT_TRUE(contains(xml, L"<LogonType>InteractiveToken</LogonType>"));
    EXPECT_TRUE(contains(xml, L"<RunLevel>HighestAvailable</RunLevel>"));
    EXPECT_TRUE(
        contains(xml, L"<Command>C:\\Tools &amp; Apps\\x.exe</Command>"));
}

TEST(autostart_task, registers_replaces_and_deletes_the_task) {
    if (!is_elevated()) {
        GTEST_SKIP() << "registering a task with highest privileges takes an "
                        "elevated process";
    }
    const com_apartment com;
    ASSERT_TRUE(ps_startup::delete_autostart_task(test_task_name));

    ASSERT_TRUE(ps_startup::register_autostart_task(test_task_name));
    // Replacing is what a start does with a task that already exists.
    ASSERT_TRUE(ps_startup::register_autostart_task(test_task_name));
    EXPECT_TRUE(ps_startup::autostart_task_exists(test_task_name));

    const registered_task task(test_task_name);
    ASSERT_TRUE(task.found());

    const auto   settings = task.settings();
    VARIANT_BOOL flag     = VARIANT_TRUE;
    settings->get_DisallowStartIfOnBatteries(&flag);
    EXPECT_EQ(flag, VARIANT_FALSE);
    flag = VARIANT_TRUE;
    settings->get_StopIfGoingOnBatteries(&flag);
    EXPECT_EQ(flag, VARIANT_FALSE);
    BSTR limit = nullptr;
    settings->get_ExecutionTimeLimit(&limit);
    EXPECT_EQ(std::wstring(limit, SysStringLen(limit)), L"PT0S");
    SysFreeString(limit);
    int priority = 0;
    settings->get_Priority(&priority);
    EXPECT_EQ(priority, 4);

    TASK_RUNLEVEL_TYPE level = TASK_RUNLEVEL_LUA;
    task.principal()->get_RunLevel(&level);
    EXPECT_EQ(level, TASK_RUNLEVEL_HIGHEST);
    EXPECT_EQ(task.first_trigger_type(), TASK_TRIGGER_LOGON);
    EXPECT_EQ(task.first_action_path(), exe_path());

    EXPECT_TRUE(ps_startup::delete_autostart_task(test_task_name));
    EXPECT_FALSE(ps_startup::autostart_task_exists(test_task_name));
    EXPECT_TRUE(ps_startup::delete_autostart_task(test_task_name));
}
