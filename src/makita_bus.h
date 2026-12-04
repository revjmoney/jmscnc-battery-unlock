// JMS CNC Battery Unlock: Copyright (C) 2026 Rev. J. Money (jmscnc.com)
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stddef.h>
#include <stdint.h>

// Low-level link to the pack's controller: a one-wire style bus on the data pad, with the
// enable pad raised for each exchange. Bit timings, gaps and the 400 ms wake mirror the Open
// Battery Information interface (its modified OneWire library), known to work on LXT packs.
namespace bus {

enum class Frame : uint8_t {
  Skip = 0xCC,     // address the pack directly, then command
  ReadRom = 0x33,  // pack answers with its 8-byte ROM first, then takes the command
};

void begin(int dataPin, int enablePin);

// One complete exchange: enable high, settle, reset, frame byte, [8 ROM bytes], command bytes,
// response bytes, enable low. Returns the reset presence pulse, for logging only: the OBI
// interface ignores it, so lxt.cpp judges a dead pack by an all-0xFF reply instead.
bool transact(Frame frame, const uint8_t* cmd, size_t cmdLen, uint8_t* rom, uint8_t* rsp,
              size_t rspLen);

// The older F0513 controller identifies itself through a two-step sequence. `which` is 0x31
// (model) or 0x32 (version). Fills the two bytes in the order they arrive.
bool f0513Query(uint8_t which, uint8_t out[2]);

}  // namespace bus
