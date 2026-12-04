// JMS CNC Battery Unlock: Copyright (C) 2026 Rev. J. Money (jmscnc.com)
// SPDX-License-Identifier: GPL-3.0-or-later
#include "lxt.h"

#include <string.h>

#include "makita_bus.h"

using bus::Frame;

namespace {

// Command bytes, as published by the Open Battery Information project for LXT packs.
const uint8_t CMD_READ_MSG[] = {0xAA, 0x00};             // 0x33 frame, 32 bytes (+8 spare)
const uint8_t CMD_MODEL[] = {0xDC, 0x0C};                // 0xCC frame, 16 bytes
const uint8_t CMD_CELLS[] = {0xD7, 0x00, 0x00, 0xFF};    // 0xCC frame, 29 bytes
const uint8_t CMD_TESTMODE[] = {0xD9, 0x96, 0xA5};       // 0x33 frame, 9 bytes
const uint8_t CMD_CLEAR_ERRORS[] = {0xDA, 0x04};         // 0x33 frame, 9 bytes
const uint8_t CMD_F0513_CLEAR[] = {0xF0, 0x00};          // 0xCC frame, 0 bytes
const uint8_t F0513_CELL[5] = {0x31, 0x32, 0x33, 0x34, 0x35};  // 0xCC frame, 2 bytes each
const uint8_t F0513_TEMP = 0x52;                         // 0xCC frame, 2 bytes

int u16le(const uint8_t* d) { return d[0] | (d[1] << 8); }

bool allFF(const uint8_t* d, size_t n) {
  for (size_t i = 0; i < n; i++)
    if (d[i] != 0xFF) return false;
  return true;
}

// Same rule as the OBI app: up to 5 attempts, and a reply that is all 0xFF (nothing pulled the
// line low) counts as a failed exchange. The reset presence pulse is NOT trusted for this.
bool request(Frame f, const uint8_t* cmd, size_t n, uint8_t* rom, uint8_t* rsp, size_t m) {
  uint8_t romBuf[8];
  for (int attempt = 0; attempt < 5; attempt++) {
    bus::transact(f, cmd, n, f == Frame::ReadRom ? romBuf : nullptr, rsp, m);
    if (m == 0) return true;
    bool romFF = f != Frame::ReadRom || allFF(romBuf, 8);
    if (!(romFF && allFF(rsp, m))) {
      if (rom) memcpy(rom, romBuf, 8);
      return true;
    }
  }
  return false;
}

bool f0513Request(uint8_t which, uint8_t out[2]) {
  for (int attempt = 0; attempt < 5; attempt++) {
    bus::f0513Query(which, out);
    if (!allFF(out, 2)) return true;
  }
  return false;
}

}  // namespace

namespace lxt {

PackInfo read() {
  PackInfo p;

  uint8_t rom[8] = {}, msg[40] = {};
  p.present = request(Frame::ReadRom, CMD_READ_MSG, 2, rom, msg, 40);
  if (!p.present) return p;
  parseMessage(rom, msg, p);

  // Model: the newer command first. Only a dead (all-FF) reply means "try the F0513 way";
  // a reply that is not a model string stays "not recognized" and the pack is never unlocked.
  uint8_t model[16] = {};
  if (request(Frame::Skip, CMD_MODEL, 2, nullptr, model, 16)) {
    if (!parseModel(model, p)) return p;
  } else {
    uint8_t m[2] = {};
    if (!f0513Request(0x31, m)) return p;  // neither way answered: unsupported pack
    parseF0513Model(m[0], m[1], p);
    request(Frame::Skip, CMD_F0513_CLEAR, 2, nullptr, nullptr, 0);
  }

  if (!p.f0513) {
    uint8_t d[29] = {};
    if (!request(Frame::Skip, CMD_CELLS, 4, nullptr, d, 29)) return p;
    parseCellData(d, p);
  } else {
    request(Frame::Skip, CMD_F0513_CLEAR, 2, nullptr, nullptr, 0);
    request(Frame::Skip, CMD_F0513_CLEAR, 2, nullptr, nullptr, 0);
    int sum = 0;
    for (int i = 0; i < 5; i++) {
      uint8_t r[2] = {};
      if (!request(Frame::Skip, &F0513_CELL[i], 1, nullptr, r, 2)) return p;
      p.cellMv[i] = u16le(r);
      sum += p.cellMv[i];
    }
    p.packMv = sum;
    uint8_t t[2] = {};
    if (request(Frame::Skip, &F0513_TEMP, 1, nullptr, t, 2)) {
      p.temp1 = u16le(t) / 100.0f;
      p.haveTemp1 = true;
    }
    p.haveCells = true;
  }
  return p;
}

void clearErrors() {
  uint8_t r[9];
  request(Frame::ReadRom, CMD_TESTMODE, 3, nullptr, r, 9);
  request(Frame::ReadRom, CMD_CLEAR_ERRORS, 2, nullptr, r, 9);
}

}  // namespace lxt
