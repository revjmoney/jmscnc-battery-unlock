// PC-side checks of the parsing and the safety rules (no ESP32 needed).
// g++ -std=c++17 -Isrc test/host_test.cpp src/pack.cpp -o host_test && ./host_test
#include <stdio.h>
#include <string.h>

#include "pack.h"

static int fails = 0;
#define CHECK(c)                                              \
  do {                                                        \
    if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } \
  } while (0)

static PackInfo healthyLocked() {
  PackInfo p;
  p.present = true;
  p.model = "BL1850B";
  p.haveMsg = true;
  p.haveCells = true;
  p.locked = true;
  for (int i = 0; i < 5; i++) p.cellMv[i] = 3700 + i * 10;
  p.packMv = 3700 * 5 + 100;
  p.haveTemp1 = true;
  p.temp1 = 22.5f;
  return p;
}

int main() {
  CHECK(nibSwap(0x12) == 0x21);
  CHECK(nibSwap(0xF0) == 0x0F);

  // Message parsing: fields at their positions in ROM(8) + message(32).
  uint8_t rom[8] = {21, 6, 15, 0, 0, 0, 0, 0};  // 2021-06-15
  uint8_t msg[32] = {};
  msg[11] = 0x30;          // raw[19] type -> nibswap 0x03
  msg[16] = 0x05;          // raw[24] capacity -> 0x50 = 80 -> 8.0 Ah
  msg[19] = 0x0C;          // raw[27] status
  msg[20] = 0x0F;          // raw[28] lock nibble set
  msg[26] = 0x10;          // raw[34] -> 0x01
  msg[27] = 0x2C;          // raw[35] -> 0xC2 => count 0x1C2 = 450
  PackInfo p;
  parseMessage(rom, msg, p);
  CHECK(p.mfgYear == 2021 && p.mfgMonth == 6 && p.mfgDay == 15);
  CHECK(p.batteryType == 3);
  CHECK(p.capacityAh > 7.95f && p.capacityAh < 8.05f);
  CHECK(p.statusCode == 0x0C);
  CHECK(p.locked);
  CHECK(p.chargeCount == 450);
  msg[20] = 0xF0;          // only the high nibble: not locked
  parseMessage(rom, msg, p);
  CHECK(!p.locked);

  // Model string.
  uint8_t m[16] = {'B', 'L', '1', '8', '5', '0', 'B', 0, 0xFF};
  PackInfo pm;
  CHECK(parseModel(m, pm) && pm.model == "BL1850B" && !pm.f0513);
  uint8_t junk[16];
  memset(junk, 0xFF, sizeof junk);
  CHECK(!parseModel(junk, pm));
  parseF0513Model(0x30, 0x18, pm);
  CHECK(pm.model == "BL1830" && pm.f0513);

  // Cell data.
  uint8_t d[29] = {};
  int vals[] = {18600, 3720, 3721, 3722, 3723, 3724};
  for (int i = 0; i < 6; i++) { d[2 * i] = vals[i] & 0xFF; d[2 * i + 1] = vals[i] >> 8; }
  d[14] = 2350 & 0xFF; d[15] = 2350 >> 8;  // 23.5
  PackInfo pc;
  parseCellData(d, pc);
  CHECK(pc.packMv == 18600 && pc.cellMv[0] == 3720 && pc.cellMv[4] == 3724);
  CHECK(pc.temp1 > 23.4f && pc.temp1 < 23.6f);

  // Safety rules.
  CHECK(checkUnlock(healthyLocked()).ok);

  PackInfo t = healthyLocked(); t.locked = false;
  CHECK(!checkUnlock(t).ok);
  t = healthyLocked(); t.present = false;
  CHECK(!checkUnlock(t).ok);
  t = healthyLocked(); t.cellMv[2] = 2400;   // low cell (also a big spread)
  CHECK(!checkUnlock(t).ok);
  t = healthyLocked(); for (int i = 0; i < 5; i++) t.cellMv[i] = 2600; t.cellMv[1] = 2950;
  t.packMv = 2600 * 4 + 2950;               // spread 350 mV
  CHECK(!checkUnlock(t).ok);
  t = healthyLocked(); t.cellMv[0] = 0;      // implausible reading
  CHECK(!checkUnlock(t).ok);
  t = healthyLocked(); t.packMv = 12000;     // pack disagrees with cells
  CHECK(!checkUnlock(t).ok);
  t = healthyLocked(); t.temp1 = 55;         // hot
  CHECK(!checkUnlock(t).ok);
  t = healthyLocked(); t.temp1 = 290;        // unit not understood
  CHECK(!checkUnlock(t).ok);
  t = healthyLocked(); t.f0513 = true;       // read-only type
  CHECK(!checkUnlock(t).ok);
  t = healthyLocked(); t.haveCells = false;
  CHECK(!checkUnlock(t).ok);
  t = healthyLocked(); for (int i = 0; i < 5; i++) t.cellMv[i] = 2500; t.packMv = 12500;  // at the limit
  CHECK(checkUnlock(t).ok);

  printf(fails ? "%d FAILED\n" : "all host tests passed\n", fails);
  return fails ? 1 : 0;
}
