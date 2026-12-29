// Just enough of the Arduino environment to run the firmware on a computer
#pragma once
#include <cmath>
#include <cstddef>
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
typedef const char *PGM_P;
typedef char __FlashStringHelper;
#define F(x) x
#define PSTR(x) x
#define strcmp_P strcmp
#define strncmp_P strncmp
struct MockSerial {
  std::string input, output;
  bool open = true;   // whether something on the computer is using the port
  void begin(long){}
  operator bool(){ return open; }
  int available(){ return input.size(); }
  int read(){ char c = input[0]; input.erase(0, 1); return c; }
  void print(const char *text){ output += text; }
  void print(char c){ output += c; }
  void print(unsigned long n){ output += std::to_string(n); }
  void print(double n, int places){ char text[40]; snprintf(text, sizeof(text), "%.*f", places, n); output += text; }
  template<class T> void println(T text){ print(text); output += "\r\n"; }
};
extern MockSerial Serial;
