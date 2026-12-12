// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/settings_store.hpp"

namespace privacy_screen::tests::fakes {

/// Loads `saved` and keeps what is saved, unless told to refuse.
class fake_settings_store final : public core::ports::settings_store {
public:
    core::settings saved;
    int            saves        = 0;
    bool           refuse_saves = false;

    core::settings load() override {
        return saved;
    }

    bool save(const core::settings& values) noexcept override {
        ++saves;
        if (refuse_saves) {
            return false;
        }
        saved = values;
        return true;
    }
};

} // namespace privacy_screen::tests::fakes
