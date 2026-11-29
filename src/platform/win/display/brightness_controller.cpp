// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/brightness_controller.hpp"

#include <windows.h>
#include <wbemidl.h>

#include <comdef.h>

#pragma comment(lib, "wbemuuid.lib")

namespace privacy_screen::win::display {

namespace {

constexpr wchar_t root_wmi_namespace[]      = L"ROOT\\WMI";
constexpr wchar_t brightness_class_name[]   = L"WmiMonitorBrightness";
constexpr wchar_t methods_class_name[]      = L"WmiMonitorBrightnessMethods";
constexpr wchar_t set_brightness_method[]   = L"WmiSetBrightness";
constexpr wchar_t current_brightness_prop[] = L"CurrentBrightness";
constexpr wchar_t instance_name_prop[]      = L"InstanceName";

IWbemLocator*  as_locator(void* p)  { return static_cast<IWbemLocator*>(p); }
IWbemServices* as_services(void* p) { return static_cast<IWbemServices*>(p); }

} // namespace

brightness_controller::brightness_controller() {
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    // Only S_OK / S_FALSE pair with CoUninitialize. RPC_E_CHANGED_MODE means
    // another owner already set a different apartment and our call did NOT
    // acquire the ref, so we must not call CoUninitialize later.
    com_initialised_ = SUCCEEDED(hr);

    CoInitializeSecurity(nullptr, -1, nullptr, nullptr,
                         RPC_C_AUTHN_LEVEL_DEFAULT,
                         RPC_C_IMP_LEVEL_IMPERSONATE,
                         nullptr, EOAC_NONE, nullptr);

    if (!initialise_wmi()) {
        return;
    }
    const auto level = query_current_brightness();
    supported_       = (level >= 0);
}

brightness_controller::~brightness_controller() {
    release_wmi();
    if (com_initialised_) {
        CoUninitialize();
        com_initialised_ = false;
    }
}

bool brightness_controller::initialise_wmi() noexcept {
    IWbemLocator* locator = nullptr;
    HRESULT       hr      = CoCreateInstance(CLSID_WbemLocator,
                                             nullptr,
                                             CLSCTX_INPROC_SERVER,
                                             IID_IWbemLocator,
                                             reinterpret_cast<void**>(&locator));
    if (FAILED(hr) || locator == nullptr) {
        return false;
    }
    locator_ = locator;

    IWbemServices* services = nullptr;
    _bstr_t        ns(root_wmi_namespace);
    hr = locator->ConnectServer(ns, nullptr, nullptr, nullptr, 0, nullptr, nullptr, &services);
    if (FAILED(hr) || services == nullptr) {
        return false;
    }

    hr = CoSetProxyBlanket(services,
                           RPC_C_AUTHN_WINNT,
                           RPC_C_AUTHZ_NONE,
                           nullptr,
                           RPC_C_AUTHN_LEVEL_CALL,
                           RPC_C_IMP_LEVEL_IMPERSONATE,
                           nullptr,
                           EOAC_NONE);
    if (FAILED(hr)) {
        services->Release();
        return false;
    }

    services_ = services;
    return true;
}

void brightness_controller::release_wmi() noexcept {
    if (services_ != nullptr) {
        as_services(services_)->Release();
        services_ = nullptr;
    }
    if (locator_ != nullptr) {
        as_locator(locator_)->Release();
        locator_ = nullptr;
    }
}

std::int32_t brightness_controller::query_current_brightness() noexcept {
    if (services_ == nullptr) {
        return -1;
    }
    IEnumWbemClassObject* enumerator = nullptr;
    const HRESULT hr = as_services(services_)->CreateInstanceEnum(
        _bstr_t(brightness_class_name),
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
        nullptr,
        &enumerator);
    if (FAILED(hr) || enumerator == nullptr) {
        return -1;
    }

    std::int32_t result = -1;
    IWbemClassObject* instance = nullptr;
    ULONG             returned = 0;
    if (enumerator->Next(2000, 1, &instance, &returned) == S_OK && returned > 0) {
        VARIANT v{};
        VariantInit(&v);
        if (instance->Get(current_brightness_prop, 0, &v, nullptr, nullptr) == S_OK) {
            if (v.vt == VT_UI1) {
                result = static_cast<std::int32_t>(v.bVal);
            } else if (v.vt == VT_I4) {
                result = v.lVal;
            }
        }
        VariantClear(&v);
        instance->Release();
    }
    enumerator->Release();
    return result;
}

bool brightness_controller::call_set_brightness(std::uint32_t level,
                                                std::uint32_t timeout_seconds) noexcept {
    if (services_ == nullptr) {
        return false;
    }

    // WmiMonitorBrightnessMethods is per-instance; grab the first.
    IEnumWbemClassObject* en = nullptr;
    HRESULT hr = as_services(services_)->CreateInstanceEnum(
        _bstr_t(methods_class_name),
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
        nullptr,
        &en);
    if (FAILED(hr) || en == nullptr) {
        return false;
    }

    IWbemClassObject* inst   = nullptr;
    ULONG             pulled = 0;
    bool              success = false;

    if (en->Next(2000, 1, &inst, &pulled) == S_OK && pulled > 0) {
        VARIANT path{};
        VariantInit(&path);
        if (inst->Get(L"__PATH", 0, &path, nullptr, nullptr) == S_OK && path.vt == VT_BSTR) {
            IWbemClassObject* method_class = nullptr;
            hr = as_services(services_)->GetObject(_bstr_t(methods_class_name),
                                                   0, nullptr, &method_class, nullptr);
            if (SUCCEEDED(hr) && method_class != nullptr) {
                IWbemClassObject* in_params_def = nullptr;
                method_class->GetMethod(set_brightness_method, 0, &in_params_def, nullptr);
                if (in_params_def != nullptr) {
                    IWbemClassObject* in_params = nullptr;
                    in_params_def->SpawnInstance(0, &in_params);
                    if (in_params != nullptr) {
                        VARIANT v{};
                        VariantInit(&v);
                        v.vt      = VT_I4;
                        v.lVal    = static_cast<LONG>(timeout_seconds);
                        in_params->Put(L"Timeout", 0, &v, 0);
                        VariantClear(&v);

                        v.vt   = VT_UI1;
                        v.bVal = static_cast<BYTE>(level);
                        in_params->Put(L"Brightness", 0, &v, 0);
                        VariantClear(&v);

                        IWbemClassObject* out_params = nullptr;
                        hr = as_services(services_)->ExecMethod(path.bstrVal,
                                                                _bstr_t(set_brightness_method),
                                                                0, nullptr, in_params,
                                                                &out_params, nullptr);
                        success = SUCCEEDED(hr);
                        if (out_params != nullptr) { out_params->Release(); }
                        in_params->Release();
                    }
                    in_params_def->Release();
                }
                method_class->Release();
            }
        }
        VariantClear(&path);
        inst->Release();
    }
    en->Release();
    return success;
}

bool brightness_controller::dim_to_black() noexcept {
    if (!supported_) {
        return false;
    }
    const auto level = query_current_brightness();
    if (level > 0) {
        saved_level_ = level;
    }
    // If the query failed (level < 0) and nothing was saved earlier,
    // refuse to dim: an arbitrary 80 on restore would be a user-visible
    // brightness jump rather than a return to the previous setting.
    if (saved_level_ < 0) {
        return false;
    }
    return call_set_brightness(0, 1);
}

bool brightness_controller::restore() noexcept {
    if (!supported_) {
        return false;
    }
    // No-op when nothing was ever saved; dim_to_black() refuses to dim
    // in that case, so there is nothing to undo.
    if (saved_level_ <= 0) {
        return true;
    }
    return call_set_brightness(static_cast<std::uint32_t>(saved_level_), 1);
}

} // namespace privacy_screen::win::display
