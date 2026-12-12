// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

namespace privacy_screen::tests::support {

/// USER objects (windows, menus, hooks...) the test process currently holds. A count that grows
/// across repeated create and destroy cycles means a leak.
inline DWORD user_object_count() noexcept {
    return GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
}

/// GDI objects (DCs, bitmaps, fonts, brushes, pens...) the test process currently holds.
inline DWORD gdi_object_count() noexcept {
    return GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
}

} // namespace privacy_screen::tests::support
