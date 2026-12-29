#pragma once
#include "Arduino.h"
struct MockEEPROM {
  uint8_t bytes[1024];
  MockEEPROM(){ memset(bytes, 0xff, sizeof(bytes)); }
  void begin(int){}
  uint8_t read(int i){ return bytes[i]; }
  void write(int i, uint8_t b){ bytes[i] = b; }
  void update(int i, uint8_t b){ bytes[i] = b; }
  bool commit(){ return true; }
};
extern MockEEPROM EEPROM;
