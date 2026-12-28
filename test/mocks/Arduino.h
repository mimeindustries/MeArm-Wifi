// Just enough of the Arduino environment to run the firmware on a computer
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
using std::isnan;
using std::isfinite;
typedef bool boolean;
#define B1001000 72
#define PROGMEM
#define max(a,b) ((a)>(b)?(a):(b))
extern unsigned long mockMillis;
inline unsigned long millis(){ return mockMillis; }
struct MockSerial {
  void begin(long){}
  template<class T> void println(T){}
};
extern MockSerial Serial;
