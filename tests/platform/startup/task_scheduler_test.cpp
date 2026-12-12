// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/startup/task_scheduler.hpp"

#include "platform/win/system/system_info.hpp"

#include <windows.h>
#include <objbase.h>
#include <taskschd.h>

#include <gtest/gtest.h>
#include <wil/com.h>
#include <wil/resource.h>

#include <optional>
#include <string>

namespace {

namespace startup = privacy_screen::win::startup;

constexpr wchar_t test_task[] = L"privacy_screen_test_logon_task";

bool contains(const std::wstring& text, const wchar_t* part) {
    return text.find(part) != std::wstring::npos;
}

class com_scope {
public:
    com_scope() noexcept
        : result_(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {}
    com_scope(const com_scope&)            = delete;
    com_scope& operator=(const com_scope&) = delete;
    ~com_scope() {
        if (SUCCEEDED(result_)) {
            CoUninitialize();
        }
    }

private:
    HRESULT result_;
};

// What Task Scheduler stored, rather than the XML that was sent.
wil::com_ptr_nothrow<ITaskDefinition> stored_definition(const wchar_t* name) {
    wil::com_ptr_nothrow<ITaskService>    service;
    wil::com_ptr_nothrow<ITaskFolder>     folder;
    wil::com_ptr_nothrow<IRegisteredTask> task;
    wil::com_ptr_nothrow<ITaskDefinition> definition;
    const VARIANT                         local{};
    if (FAILED(CoCreateInstance(__uuidof(TaskScheduler), nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(service.put())))
        || FAILED(service->Connect(local, local, local, local))
        || FAILED(service->GetFolder(wil::make_bstr(L"\\").get(), folder.put()))
        || FAILED(folder->GetTask(wil::make_bstr(name).get(), task.put()))
        || FAILED(task->get_Definition(definition.put()))) {
        return nullptr;
    }
    return definition;
}

} // namespace

TEST(task_scheduler, escapes_the_characters_xml_reserves) {
    EXPECT_EQ(startup::escape_xml(L"a&b<c>d\"e'f"), L"a&amp;b&lt;c&gt;d&quot;e&apos;f");
    EXPECT_EQ(startup::escape_xml(L"C:\\Apps\\Privacy Screen\\x.exe"),
              L"C:\\Apps\\Privacy Screen\\x.exe");
}

TEST(task_scheduler, removes_the_quotes_around_a_program) {
    EXPECT_EQ(startup::unquoted(L"\"C:\\Apps\\x.exe\""), L"C:\\Apps\\x.exe");
    EXPECT_EQ(startup::unquoted(L"C:\\Apps\\x.exe"), L"C:\\Apps\\x.exe");
    EXPECT_EQ(startup::unquoted(L"\""), L"\"");
    EXPECT_EQ(startup::unquoted(L""), L"");
}

// The defaults stop the task on battery power and after three days, which ends the app in the
// middle of a session.
TEST(task_scheduler, keeps_the_app_running_on_battery_and_without_a_time_limit) {
    const auto xml = startup::logon_task_xml(L"C:\\x.exe", L"S-1-5-21-1");

    EXPECT_TRUE(contains(xml, L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"));
    EXPECT_TRUE(contains(xml, L"<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"));
    EXPECT_TRUE(contains(xml, L"<ExecutionTimeLimit>PT0S</ExecutionTimeLimit>"));
    EXPECT_TRUE(contains(xml, L"<Priority>4</Priority>"));
}

TEST(task_scheduler, starts_the_program_elevated_when_the_user_signs_in) {
    const auto xml = startup::logon_task_xml(L"C:\\Tools & Apps\\x.exe", L"S-1-5-21-1");

    EXPECT_TRUE(contains(xml, L"<LogonTrigger>"));
    EXPECT_TRUE(contains(xml, L"<UserId>S-1-5-21-1</UserId>"));
    EXPECT_TRUE(contains(xml, L"<LogonType>InteractiveToken</LogonType>"));
    EXPECT_TRUE(contains(xml, L"<RunLevel>HighestAvailable</RunLevel>"));
    EXPECT_TRUE(contains(xml, L"<Command>C:\\Tools &amp; Apps\\x.exe</Command>"));
}

TEST(task_scheduler, reads_a_missing_task_as_absent) {
    const com_scope         com;
    startup::task_scheduler scheduler;

    const auto program = scheduler.program(L"privacy_screen_test_task_that_does_not_exist");

    ASSERT_TRUE(program.has_value());
    EXPECT_EQ(*program, std::nullopt);
}

TEST(task_scheduler, registers_replaces_and_deletes_a_task) {
    if (!privacy_screen::win::system::is_process_elevated()) {
        GTEST_SKIP() << "registering a task with highest privileges takes an elevated process";
    }
    const com_scope         com;
    startup::task_scheduler scheduler;
    ASSERT_TRUE(scheduler.delete_task(test_task));

    ASSERT_TRUE(scheduler.register_task(test_task, L"C:\\Apps\\first.exe"));
    ASSERT_TRUE(scheduler.register_task(test_task, L"C:\\Tools & Apps\\second.exe"));
    const auto program = scheduler.program(test_task);
    ASSERT_TRUE(program.has_value());
    EXPECT_EQ(*program, std::optional<std::wstring>(L"C:\\Tools & Apps\\second.exe"));

    const auto definition = stored_definition(test_task);
    ASSERT_TRUE(definition);
    wil::com_ptr_nothrow<ITaskSettings> settings;
    ASSERT_TRUE(SUCCEEDED(definition->get_Settings(settings.put())));
    VARIANT_BOOL flag = VARIANT_TRUE;
    settings->get_DisallowStartIfOnBatteries(&flag);
    EXPECT_EQ(flag, VARIANT_FALSE);
    flag = VARIANT_TRUE;
    settings->get_StopIfGoingOnBatteries(&flag);
    EXPECT_EQ(flag, VARIANT_FALSE);
    wil::unique_bstr limit;
    settings->get_ExecutionTimeLimit(limit.put());
    EXPECT_STREQ(limit.get(), L"PT0S");
    int priority = 0;
    settings->get_Priority(&priority);
    EXPECT_EQ(priority, 4);

    wil::com_ptr_nothrow<IPrincipal> principal;
    ASSERT_TRUE(SUCCEEDED(definition->get_Principal(principal.put())));
    TASK_RUNLEVEL_TYPE level = TASK_RUNLEVEL_LUA;
    principal->get_RunLevel(&level);
    EXPECT_EQ(level, TASK_RUNLEVEL_HIGHEST);

    wil::com_ptr_nothrow<ITriggerCollection> triggers;
    wil::com_ptr_nothrow<ITrigger>           trigger;
    ASSERT_TRUE(SUCCEEDED(definition->get_Triggers(triggers.put())));
    ASSERT_TRUE(SUCCEEDED(triggers->get_Item(1, trigger.put())));
    TASK_TRIGGER_TYPE2 type = TASK_TRIGGER_EVENT;
    trigger->get_Type(&type);
    EXPECT_EQ(type, TASK_TRIGGER_LOGON);
    const auto logon = trigger.try_query<ILogonTrigger>();
    ASSERT_TRUE(logon);
    wil::unique_bstr user;
    logon->get_UserId(user.put());
    // Without a user, the task would start the app when anyone signs in.
    EXPECT_GT(SysStringLen(user.get()), 0U);

    ASSERT_TRUE(scheduler.delete_task(test_task));
    const auto gone = scheduler.program(test_task);
    ASSERT_TRUE(gone.has_value());
    EXPECT_EQ(*gone, std::nullopt);
    EXPECT_TRUE(scheduler.delete_task(test_task));
}
