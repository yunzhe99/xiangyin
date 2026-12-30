// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 YoukaiCat. Adapted from QTranslate for Xiangyin, December 2026.
#pragma once

#include <QtGlobal>

// Helpers around the OS rules for bringing windows to the foreground and
// sending text input to the window the user is working in.
namespace Platform
{

quintptr foregroundWindow();

// True if `window` is still the foreground window. Used before pasting a
// translation, so a delayed answer cannot be inserted into another program.
bool isForegroundWindow(quintptr window);

// Simulate Ctrl+V in the foreground window using SendInput.
bool sendPasteShortcut();

} // namespace Platform
