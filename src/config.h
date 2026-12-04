// JMS CNC Battery Unlock: Copyright (C) 2026 Rev. J. Money (jmscnc.com)
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Wiring (see README): both lines get a 4.7k pull-up to 3.3 V. NEVER 5 V, it kills the ESP32 pins.
// GPIO 26 and 27 are plain I/O on the WROOM-32 (not strapping pins, not input-only).
constexpr int PIN_DATA = 26;    // battery "OneWire" pad
constexpr int PIN_ENABLE = 27;  // battery "Enable" pad

// Open hotspot, no password (owner's call). Joining it pops the control page up on the phone.
constexpr const char* AP_SSID = "JMSCNC-Unlock";
