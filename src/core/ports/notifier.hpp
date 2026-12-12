// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/presentation/views.hpp"

namespace privacy_screen::core::ports {

/// Shows short notifications to the local user.
class notifier {
public:
    notifier()                           = default;
    notifier(const notifier&)            = delete;
    notifier(notifier&&)                 = delete;
    notifier& operator=(const notifier&) = delete;
    notifier& operator=(notifier&&)      = delete;
    virtual ~notifier()                  = default;

    virtual void show(const notification& message) noexcept = 0;
};

} // namespace privacy_screen::core::ports
