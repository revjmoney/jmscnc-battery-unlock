// JMS CNC Battery Unlock: Copyright (C) 2026 Rev. J. Money (jmscnc.com)
// SPDX-License-Identifier: GPL-3.0-or-later
#include "pack.h"

#include <stdio.h>

namespace {

int u16le(const uint8_t* d, int i) { return d[i] | (d[i + 1] << 8); }

std::string fmtV(int mv) {
  char buf[16];
  snprintf(buf, sizeof buf, "%.2f V", mv / 1000.0);
  return buf;
}

}  // namespace

uint8_t nibSwap(uint8_t b) { return static_cast<uint8_t>((b >> 4) | (b << 4)); }

void parseMessage(const uint8_t rom[8], const uint8_t msg[32], PackInfo& p) {
  for (int i = 0; i < 8; i++) p.rom[i] = rom[i];
  for (int i = 0; i < 32; i++) p.msg[i] = msg[i];
  p.haveMsg = true;

  // Field positions, counted in the 40 bytes ROM + message.
  uint8_t raw[40];
  for (int i = 0; i < 8; i++) raw[i] = rom[i];
  for (int i = 0; i < 32; i++) raw[8 + i] = msg[i];

  p.mfgYear = 2000 + raw[0];
  p.mfgMonth = raw[1];
  p.mfgDay = raw[2];
  p.batteryType = nibSwap(raw[19]);
  p.capacityAh = nibSwap(raw[24]) / 10.0f;
  p.statusCode = raw[27];
  p.locked = (raw[28] & 0x0F) != 0;
  p.chargeCount = ((nibSwap(raw[34]) << 8) | nibSwap(raw[35])) & 0x0FFF;
}

bool parseModel(const uint8_t d[16], PackInfo& p) {
  if (d[0] != 'B' || d[1] != 'L') return false;
  std::string m;
  for (int i = 0; i < 7; i++) {
    char c = static_cast<char>(d[i]);
    bool alnum = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    if (!alnum) break;
    m += c;
  }
  if (m.size() < 4) return false;
  p.model = m;
  p.f0513 = false;
  return true;
}

void parseF0513Model(uint8_t first, uint8_t second, PackInfo& p) {
  char buf[12];
  snprintf(buf, sizeof buf, "BL%X%X", second, first);
  p.model = buf;
  p.f0513 = true;
}

void parseCellData(const uint8_t d[29], PackInfo& p) {
  p.packMv = u16le(d, 0);
  for (int i = 0; i < 5; i++) p.cellMv[i] = u16le(d, 2 + 2 * i);
  p.temp1 = u16le(d, 14) / 100.0f;
  p.temp2 = u16le(d, 16) / 100.0f;
  p.haveTemp1 = p.haveTemp2 = true;
  p.haveCells = true;
}

Verdict checkUnlock(const PackInfo& p) {
  Verdict v;
  auto no = [&](const std::string& why) { v.reasons.push_back(why); };

  if (!p.present) {
    no("No battery answered. Check the wiring and that the pack is seated.");
    return v;
  }
  if (p.model.empty()) {
    no("Pack model not recognized, or the pack did not answer the model request.");
    return v;
  }
  if (!p.haveMsg || !p.haveCells) {
    no("The pack could not be read completely.");
    return v;
  }
  if (p.f0513) no("This older pack type (F0513 controller) is read-only here; unlocking is not supported.");
  if (!p.locked) no("The pack is not locked; there is nothing to clear.");

  int lo = 99999, hi = 0, sum = 0;
  bool plausible = true;
  for (int i = 0; i < 5; i++) {
    int mv = p.cellMv[i];
    if (mv < PLAUSIBLE_CELL_LO || mv > PLAUSIBLE_CELL_HI) plausible = false;
    if (mv < lo) lo = mv;
    if (mv > hi) hi = mv;
    sum += mv;
  }
  if (!plausible) {
    no("A cell reading is outside 1.0 to 4.4 V, so the readings cannot be trusted.");
  } else {
    if (lo < MIN_CELL_MV)
      no("Lowest cell is " + fmtV(lo) + ", under " + fmtV(MIN_CELL_MV) +
         ". A cell this low may be damaged inside. Do not use; recycle the pack.");
    if (hi - lo > MAX_SPREAD_MV)
      no("Cells are " + fmtV(hi - lo) + " apart (limit " + fmtV(MAX_SPREAD_MV) +
         "). One cell is weak or failing. Do not use; recycle the pack.");
    if (!p.f0513 && (p.packMv - sum > MAX_PACK_MISMATCH_MV || sum - p.packMv > MAX_PACK_MISMATCH_MV))
      no("Pack voltage (" + fmtV(p.packMv) + ") does not match the cells (" + fmtV(sum) +
         "). The readings cannot be trusted.");
  }

  if (!p.haveTemp1 || p.temp1 < -20 || p.temp1 > 100) {
    no("Temperature reading not understood, so the pack cannot be checked for heat.");
  } else if (p.temp1 > MAX_TEMP_C) {
    char buf[96];
    snprintf(buf, sizeof buf, "Pack is %.0f C (limit %.0f C). Let it cool, or it has a real problem.",
             p.temp1, MAX_TEMP_C);
    no(buf);
  }

  v.ok = v.reasons.empty();
  return v;
}
