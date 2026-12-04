// JMS CNC Battery Unlock: Copyright (C) 2026 Rev. J. Money (jmscnc.com)
// SPDX-License-Identifier: GPL-3.0-or-later
#include "makita_bus.h"

#include <Arduino.h>
#include <esp_rom_sys.h>
#include <soc/gpio_reg.h>

namespace {

int gEnable = -1;
uint32_t gMask = 0;  // data pin bit; pins 0..31 only (26 is used)
portMUX_TYPE gMux = portMUX_INITIALIZER_UNLOCKED;

// The data pin's output latch is held at 0, so "drive" means enable the output (pull low) and
// "release" means disable it and let the 4.7k pull-up raise the line.
// Timings are the OBI project's modified OneWire values (slower than standard 1-Wire), which
// is what these packs are known to answer to.
inline void IRAM_ATTR lineLow() {
  REG_WRITE(GPIO_OUT_W1TC_REG, gMask);
  REG_WRITE(GPIO_ENABLE_W1TS_REG, gMask);
}
inline void IRAM_ATTR lineDriveHigh() { REG_WRITE(GPIO_OUT_W1TS_REG, gMask); }  // while enabled
inline void IRAM_ATTR lineRelease() {
  REG_WRITE(GPIO_ENABLE_W1TC_REG, gMask);
  REG_WRITE(GPIO_OUT_W1TC_REG, gMask);
}
inline bool IRAM_ATTR lineHigh() { return (REG_READ(GPIO_IN_REG) & gMask) != 0; }
inline void us(uint32_t n) { esp_rom_delay_us(n); }

bool IRAM_ATTR resetPulse() {
  // Wait for the line to float high first (a stuck-low line means a wiring fault).
  int tries = 125;
  while (!lineHigh()) {
    if (--tries == 0) return false;
    esp_rom_delay_us(2);
  }
  lineLow();
  esp_rom_delay_us(750);
  portENTER_CRITICAL(&gMux);
  lineRelease();
  esp_rom_delay_us(70);
  bool present = !lineHigh();
  portEXIT_CRITICAL(&gMux);
  esp_rom_delay_us(410);
  return present;
}

// Each bit ends with the line actively driven high (as OBI does); the byte writer releases it.
void IRAM_ATTR writeBit(bool one) {
  portENTER_CRITICAL(&gMux);
  lineLow();
  esp_rom_delay_us(one ? 12 : 100);
  lineDriveHigh();
  portEXIT_CRITICAL(&gMux);
  esp_rom_delay_us(one ? 120 : 30);
}

bool IRAM_ATTR readBit() {
  portENTER_CRITICAL(&gMux);
  lineLow();
  esp_rom_delay_us(10);
  lineRelease();
  esp_rom_delay_us(10);
  bool b = lineHigh();
  portEXIT_CRITICAL(&gMux);
  esp_rom_delay_us(53);
  return b;
}

void writeByte(uint8_t v) {
  for (int i = 0; i < 8; i++) writeBit((v >> i) & 1);  // LSB first
  portENTER_CRITICAL(&gMux);
  lineRelease();  // back to the pull-up between bytes
  portEXIT_CRITICAL(&gMux);
}

uint8_t readByte() {
  uint8_t v = 0;
  for (int i = 0; i < 8; i++)
    if (readBit()) v |= (1u << i);
  return v;
}

void enableOn() {
  digitalWrite(gEnable, HIGH);
  delay(400);  // the pack's controller needs this long to wake
}

void enableOff() { digitalWrite(gEnable, LOW); }

}  // namespace

namespace bus {

void begin(int dataPin, int enablePin) {
  gEnable = enablePin;
  gMask = 1ul << dataPin;
  pinMode(enablePin, OUTPUT);
  digitalWrite(enablePin, LOW);
  pinMode(dataPin, INPUT);                  // routes the pin to GPIO with input enabled
  REG_WRITE(GPIO_OUT_W1TC_REG, gMask);      // output latch 0
  lineRelease();
}

bool transact(Frame frame, const uint8_t* cmd, size_t cmdLen, uint8_t* rom, uint8_t* rsp,
              size_t rspLen) {
  enableOn();
  bool present = resetPulse();
  us(400);
  writeByte(static_cast<uint8_t>(frame));
  if (frame == Frame::ReadRom) {
    for (int i = 0; i < 8; i++) {
      us(90);
      uint8_t b = readByte();
      if (rom) rom[i] = b;
    }
  }
  for (size_t i = 0; i < cmdLen; i++) {
    us(90);
    writeByte(cmd[i]);
  }
  for (size_t i = 0; i < rspLen; i++) {
    us(90);
    rsp[i] = readByte();
  }
  enableOff();
  return present;
}

bool f0513Query(uint8_t which, uint8_t out[2]) {
  enableOn();
  bool present = resetPulse();
  us(400);
  writeByte(0xCC);
  us(90);
  writeByte(0x99);
  delay(400);
  resetPulse();
  us(400);
  writeByte(which);
  us(90);
  out[0] = readByte();
  us(90);
  out[1] = readByte();
  enableOff();
  return present;
}

}  // namespace bus
