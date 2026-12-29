#ifndef MeArmBoard_h
#define MeArmBoard_h

#include "Arduino.h"

// There are two versions of the firmware, and the board decides which one gets built:
//   MeArm-Marceau.h   boards with WiFi, which serve the web page themselves
//   MeArm-Serial.h    boards without, which are controlled over USB from a hosted page
#if defined(ESP8266) || defined(ESP32) || (defined(ARDUINO_ARCH_RP2040) && PICO_CYW43_SUPPORTED)
  #define MEARM_WIFI 1
#endif

// The servo pins are GPIO numbers, or the numbers printed on an Arduino
#if defined(ARDUINO_ARCH_RP2040)
  // MeArm Pico board
  #define MEARM_DEFAULT_BASE_PIN 6
  #define MEARM_DEFAULT_LEFT_PIN 7
  #define MEARM_DEFAULT_RIGHT_PIN 8
  #define MEARM_DEFAULT_GRIP_PIN 9
#elif defined(MEARM_WIFI)
  // MeArm WiFi board
  #define MEARM_DEFAULT_BASE_PIN 16
  #define MEARM_DEFAULT_RIGHT_PIN 12
  #define MEARM_DEFAULT_LEFT_PIN 14
  #define MEARM_DEFAULT_GRIP_PIN 13
#else
  // Arduino Uno, wired the same way as for the other MeArm sketches
  #define MEARM_DEFAULT_BASE_PIN 11
  #define MEARM_DEFAULT_LEFT_PIN 10
  #define MEARM_DEFAULT_RIGHT_PIN 9
  #define MEARM_DEFAULT_GRIP_PIN 6
#endif

// The joystick ADC (PCF8591) is on I2C.
#ifdef ARDUINO_ARCH_RP2040
  // Pico MeArm: SDA on GP10, SCL on GP11 (the Pico's I2C1 block, i.e. Wire1;
  // pcf8591.cpp picks the bus from the pins)
  #define I2C_DATA 10u
  #define I2C_CLOCK 11u
#else
  #define I2C_DATA 0u
  #define I2C_CLOCK 2u
#endif
#define PCF8591_ADDRESS 0x48

#endif
