// JMS CNC Battery Unlock: Copyright (C) 2026 Rev. J. Money (jmscnc.com)
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#include <string>
#include <vector>

// Everything we know about a pack after a read. Pure data, no Arduino types, so the parsing and
// the safety rules build and test on a PC too (test/host_test.cpp).
struct PackInfo {
  bool present = false;      // the pack answered on the bus
  bool f0513 = false;        // older controller: diagnostics only, never unlocked here
  std::string model;         // e.g. "BL1850B"; empty if not identified
  uint8_t rom[8] = {};
  uint8_t msg[32] = {};
  bool haveMsg = false;

  int mfgDay = 0, mfgMonth = 0, mfgYear = 0;
  int chargeCount = 0;
  bool locked = false;
  uint8_t statusCode = 0;    // raw status byte; the meaning of each code is not yet known
  float capacityAh = 0;
  int batteryType = 0;

  bool haveCells = false;
  int packMv = 0;            // from the pack's own measurement (sum of cells on F0513)
  int cellMv[5] = {};
  bool haveTemp1 = false, haveTemp2 = false;
  float temp1 = 0, temp2 = 0;  // as reported, /100; believed to be deg C (verify on the bench)
};

uint8_t nibSwap(uint8_t b);

// rom = 8 bytes the pack sent after 0x33, msg = the 32 message bytes after them.
void parseMessage(const uint8_t rom[8], const uint8_t msg[32], PackInfo& p);
// 16 bytes from the model command; returns false if it does not look like a model string.
bool parseModel(const uint8_t d[16], PackInfo& p);
// F0513 model query: the two bytes in the order they arrived.
void parseF0513Model(uint8_t first, uint8_t second, PackInfo& p);
// 29 bytes from the cell data command.
void parseCellData(const uint8_t d[29], PackInfo& p);

// ---- Safety rules: the ESP32 decides, never the web page. -------------------------------
constexpr int MIN_CELL_MV = 2500;         // any cell below this: refuse (deep discharge)
constexpr int MAX_SPREAD_MV = 300;        // cells further apart than this: refuse
constexpr float MAX_TEMP_C = 50.0f;       // hotter than this: refuse
constexpr int PLAUSIBLE_CELL_LO = 1000;   // outside 1.0 to 4.4 V the reading itself is suspect
constexpr int PLAUSIBLE_CELL_HI = 4400;
constexpr int MAX_PACK_MISMATCH_MV = 500; // pack reading vs. sum of cells

struct Verdict {
  bool ok = false;                   // true = unlock allowed
  std::vector<std::string> reasons;  // why not (empty when ok)
};

Verdict checkUnlock(const PackInfo& p);
