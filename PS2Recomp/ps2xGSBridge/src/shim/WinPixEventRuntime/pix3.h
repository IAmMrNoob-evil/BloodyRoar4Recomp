// SPDX-License-Identifier: GPL-3.0+
// Stands in for the PIX event runtime (graphics debugger markers): the markers do nothing here,
// so no WinPixEventRuntime.dll is needed next to the game.
#pragma once
#include <windows.h>
#define PIX_COLOR(r, g, b) ((UINT64)(0xFF000000u | ((UINT64)(r) << 16) | ((UINT64)(g) << 8) | (UINT64)(b)))
template <typename... Args> inline void PIXBeginEvent(Args &&...) {}
template <typename... Args> inline void PIXEndEvent(Args &&...) {}
template <typename... Args> inline void PIXSetMarker(Args &&...) {}
