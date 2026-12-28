#!/bin/sh
# Builds the firmware for this computer and runs it with simulated servos, as each kind of board. Needs g++
set -e
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
for board in ESP8266 ARDUINO_ARCH_RP2040; do
  echo "$board"
  g++ -std=c++17 -O1 -fpermissive -w -funsigned-char -D$board -Itest/mocks -Isrc \
    test/commands_test.cpp src/MeArm-Marceau.cpp src/lib/MeArmServo.cpp src/lib/pcf8591.cpp -o "$out/test"
  "$out/test"
done
