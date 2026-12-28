#pragma once
#include "Arduino.h"
struct Servo;
inline std::map<int, Servo *> &mockServos(){ static std::map<int, Servo *> servos; return servos; }   // by pin
struct Servo {
  int pulse = 0, pin = -1, lowest = 0, highest = 0;
  bool on = false;
  void attach(int p, int min, int max, int start = 0){ on = true; pin = p; lowest = min; highest = max; mockServos()[p] = this; if(start) writeMicroseconds(start); }
  void detach(){ on = false; }
  void writeMicroseconds(int us){ pulse = us < lowest ? lowest : us > highest ? highest : us; }
};
