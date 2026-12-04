// JMS CNC Battery Unlock: Copyright (C) 2026 Rev. J. Money (jmscnc.com)
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pack.h"

// LXT pack commands, built on the bus driver.
namespace lxt {

// Full read: message (ROM, lock state, status, cycles), model, cells, temperatures.
PackInfo read();

// Sends test mode + clear errors. Call ONLY after checkUnlock() passed on a fresh read.
void clearErrors();

}  // namespace lxt
