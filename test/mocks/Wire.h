#pragma once
#include "Arduino.h"
struct TwoWire {
  int values[4] = {128, 128, 128, 128}, next = 0;
  bool setSDA(int){ return true; }
  bool setSCL(int){ return true; }
  void begin(){}
  void begin(int, int){}
  void beginTransmission(int){}
  void write(int){}
  int endTransmission(){ next = 0; return 0; }
  void requestFrom(int, int){}
  int read(){ int i = next++; return i ? values[i - 1] : 0; }
};
extern TwoWire Wire, Wire1;
