#pragma once
#include "Arduino.h"
struct Servo {
  int pulse = 0;
  bool on = false;
  void attach(int, int, int, int start = 0){ on = true; if(start) pulse = start; }
  void detach(){ on = false; }
  void writeMicroseconds(int us){ pulse = us; }
};
