// MeArm on a Raspberry Pi Pico W, with all of the apps inside the sketch.
// There's nothing to upload to the filesystem, so set Tools -> Flash Size to
// "2MB (no FS)" (or "4MB (no FS)" on a Pico 2 W).
#include <MeArm-Marceau.h>
#include "src/web.h"

MeArm meArm;

void setup(){
  meArm.begin();
}

void loop(){
  meArm.loop();
}
