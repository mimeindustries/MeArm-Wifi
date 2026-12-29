#!/bin/sh
# Builds the firmware for this computer and runs it with simulated servos, as each kind of board. Needs g++
set -e
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
for board in "ESP8266" "ARDUINO_ARCH_RP2040 -DPICO_CYW43_SUPPORTED=1"; do
  echo "$board"
  g++ -std=c++17 -O1 -fpermissive -w -funsigned-char -D$board -Itest/mocks -Isrc \
    test/commands_test.cpp src/MeArm-Marceau.cpp src/lib/MeArmJoints.cpp src/lib/MeArmServo.cpp src/lib/pcf8591.cpp -o "$out/test"
  "$out/test"
done
# The firmware for boards without WiFi
for board in "ARDUINO_ARCH_RP2040" "ARDUINO_ARCH_UNO"; do
  echo "Serial: $board"
  g++ -std=c++17 -O1 -fpermissive -w -funsigned-char -D$board -Itest/mocks -Isrc \
    test/serial_test.cpp src/MeArm-Serial.cpp src/lib/MeArmMessage.cpp src/lib/MeArmJoints.cpp src/lib/MeArmServo.cpp src/lib/pcf8591.cpp -o "$out/test"
  "$out/test"
done
