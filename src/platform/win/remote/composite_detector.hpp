// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/remote_session_detector.hpp"

#include <string>
#include <vector>

namespace privacy_screen::win::remote {

/// OR-composition over several detectors. Reports `remote_active`
/// as soon as any inner detector does, and carries its `last_evidence`
/// forward so toasts and the tray tooltip still name the specific
/// trigger ("AnyDesk session" vs "remoting_desktop.exe").
///
/// Non-owning pointers; lifetime is the composition root's problem.
/// Order matters only for which detector's evidence string wins when
/// multiple fire on the same tick; put the more descriptive detector
/// first.
class composite_detector final : public core::ports::remote_session_detector {
public:
    composite_detector() = default;

    void add(core::ports::remote_session_detector* inner);

    [[nodiscard]] state            poll() noexcept override;
    [[nodiscard]] std::string_view last_evidence() const noexcept override;

private:
    std::vector<core::ports::remote_session_detector*> inner_;
    std::string                                        last_evidence_;
};

} // namespace privacy_screen::win::remote
