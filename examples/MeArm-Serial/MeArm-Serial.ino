// MeArm on a board without WiFi: a Raspberry Pi Pico or Pico 2, or an Arduino
// Uno. Upload this, then control it over the USB cable from the web page. See
// "Control over USB" in the README.
#include <MeArm-Serial.h>

MeArmSerial meArm;

void setup(){
  // If your servos are on different pins: base, right, left, grip
  // meArm.setServoPins(11, 9, 10, 6);
  meArm.begin();
}

void loop(){
  meArm.loop();
}
