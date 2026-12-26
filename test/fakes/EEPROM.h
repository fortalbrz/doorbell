#pragma once
#include "Arduino.h"

namespace sim {
inline uint8_t flash[16] = {0xFF, 0xFF, 0xFF, 0xFF};  // erased flash reads as 0xFF
inline int flashCommits = 0;
}

struct FakeEEPROM {
  uint8_t data[16];
  bool dirty = false;
  void begin(size_t) { memcpy(data, sim::flash, sizeof data); }
  uint8_t read(int address) { return data[address]; }
  void write(int address, uint8_t value) {
    dirty |= data[address] != value;
    data[address] = value;
  }
  bool commit() {
    sim::forbidInIsr("EEPROM.commit");
    if (dirty) { memcpy(sim::flash, data, sizeof data); sim::flashCommits++; dirty = false; }
    return true;
  }
};
inline FakeEEPROM EEPROM;
