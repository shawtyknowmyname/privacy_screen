// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/wmi_backlight.hpp"

#include <windows.h>
#include <wbemidl.h>

#include <wil/com.h>
#include <wil/resource.h>

#include <algorithm>

namespace privacy_screen::win::display {

namespace {

constexpr wchar_t wmi_namespace[]    = L"ROOT\\WMI";
constexpr wchar_t brightness_class[] = L"WmiMonitorBrightness";
constexpr wchar_t methods_class[]    = L"WmiMonitorBrightnessMethods";
constexpr wchar_t set_method[]       = L"WmiSetBrightness";

// How long one enumeration step may take before the panel counts as absent.
constexpr long enumeration_timeout_ms = 2000;

// Seconds the driver may take to reach the new level.
constexpr LONG transition_seconds = 1;

// The process never calls `CoInitializeSecurity`, so each WMI proxy gets its security set
// directly: calling a WMI method takes impersonation, and an enumerator does not inherit the
// setting from the service that returned it.
bool allow_impersonation(IUnknown* proxy) noexcept {
    return SUCCEEDED(CoSetProxyBlanket(proxy, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                                       RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr,
                                       EOAC_NONE));
}

wil::com_ptr_nothrow<IWbemServices> connect() noexcept {
    const auto locator = wil::CoCreateInstanceNoThrow<WbemLocator, IWbemLocator>();
    const auto name    = wil::make_bstr_nothrow(wmi_namespace);
    if (!locator || !name) {
        return nullptr;
    }
    wil::com_ptr_nothrow<IWbemServices> services;
    if (FAILED(locator->ConnectServer(name.get(), nullptr, nullptr, nullptr, 0, nullptr, nullptr,
                                      services.put()))
        || !allow_impersonation(services.get())) {
        return nullptr;
    }
    return services;
}

// The first instance is the built-in panel; external monitors do not implement these classes.
wil::com_ptr_nothrow<IWbemClassObject> first_instance(IWbemServices* services,
                                                      const wchar_t* class_name) noexcept {
    const auto name = wil::make_bstr_nothrow(class_name);
    if (!name) {
        return nullptr;
    }
    wil::com_ptr_nothrow<IEnumWbemClassObject> instances;
    if (FAILED(services->CreateInstanceEnum(name.get(),
                                            WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
                                            nullptr, instances.put()))
        || !allow_impersonation(instances.get())) {
        return nullptr;
    }
    wil::com_ptr_nothrow<IWbemClassObject> instance;
    ULONG                                  returned = 0;
    if (instances->Next(enumeration_timeout_ms, 1, instance.put(), &returned) != WBEM_S_NO_ERROR
        || returned == 0) {
        return nullptr;
    }
    return instance;
}

} // namespace

std::optional<std::uint8_t> wmi_backlight::level() noexcept {
    const auto services = connect();
    if (!services) {
        return std::nullopt;
    }
    const auto panel = first_instance(services.get(), brightness_class);
    if (!panel) {
        return std::nullopt;
    }

    wil::unique_variant value;
    if (FAILED(panel->Get(L"CurrentBrightness", 0, value.addressof(), nullptr, nullptr))) {
        return std::nullopt;
    }
    if (value.vt == VT_UI1) {
        return value.bVal;
    }
    if (value.vt == VT_I4) {
        return static_cast<std::uint8_t>(std::clamp<LONG>(value.lVal, 0, 100));
    }
    return std::nullopt;
}

bool wmi_backlight::set_level(std::uint8_t percent) noexcept {
    const auto services = connect();
    if (!services) {
        return false;
    }
    const auto panel = first_instance(services.get(), methods_class);
    if (!panel) {
        return false;
    }
    wil::unique_variant path;
    if (FAILED(panel->Get(L"__PATH", 0, path.addressof(), nullptr, nullptr))
        || path.vt != VT_BSTR) {
        return false;
    }

    const auto class_name  = wil::make_bstr_nothrow(methods_class);
    const auto method_name = wil::make_bstr_nothrow(set_method);
    if (!class_name || !method_name) {
        return false;
    }
    wil::com_ptr_nothrow<IWbemClassObject> definition;
    wil::com_ptr_nothrow<IWbemClassObject> signature;
    wil::com_ptr_nothrow<IWbemClassObject> arguments;
    if (FAILED(services->GetObject(class_name.get(), 0, nullptr, definition.put(), nullptr))
        || FAILED(definition->GetMethod(set_method, 0, signature.put(), nullptr)) || !signature
        || FAILED(signature->SpawnInstance(0, arguments.put()))) {
        return false;
    }

    VARIANT timeout{};
    timeout.vt   = VT_I4;
    timeout.lVal = transition_seconds;
    VARIANT brightness{};
    brightness.vt   = VT_UI1;
    brightness.bVal = percent;
    if (FAILED(arguments->Put(L"Timeout", 0, &timeout, 0))
        || FAILED(arguments->Put(L"Brightness", 0, &brightness, 0))) {
        return false;
    }
    return SUCCEEDED(services->ExecMethod(path.bstrVal, method_name.get(), 0, nullptr,
                                          arguments.get(), nullptr, nullptr));
}

} // namespace privacy_screen::win::display
