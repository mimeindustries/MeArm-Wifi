#include "MeArmJoints.h"

MeArmJoints::MeArmJoints(){
  setServoPins(MEARM_DEFAULT_BASE_PIN, MEARM_DEFAULT_RIGHT_PIN, MEARM_DEFAULT_LEFT_PIN, MEARM_DEFAULT_GRIP_PIN);
}

void MeArmJoints::setServoPins(uint8_t _basePin, uint8_t _rightPin, uint8_t _leftPin, uint8_t _gripPin){
  basePin = _basePin;
  rightPin = _rightPin;
  leftPin = _leftPin;
  gripPin = _gripPin;
}

// Each joint: begin(pin, min, max, offset)
//   min, max  servo angles (0-180, i.e. 500-2500us) the joint may never go
//             beyond. They're also the default limits: setLimits, the UI's
//             Adjust limits and saved limits can only narrow the joint within
//             them, and resetLimits / Defaults go back to them.
//   offset    the servo angle the joint calls 0. Commands use angles relative
//             to it: commanded angle = servo angle - offset.
// setReversed(true) before begin() makes a joint's commanded angles run the
// other way: commanded angle = offset - servo angle.
void MeArmJoints::setupServos(){
#if defined(ARDUINO_ARCH_RP2040) || !defined(MEARM_WIFI)
  // The same limits as the other firmware for the MeArm Pico board
  // (https://github.com/MeArm/mearm-pico) and the Uno. The offsets match the
  // WiFi board.
  base.begin(basePin, 1, 179, 90);
  right.setReversed(true);
  right.begin(rightPin, 30, 130, 180);
  left.begin(leftPin, 35, 170, 20);
  grip.begin(gripPin, 80, 170, 0);
#else
  base.begin(basePin, 0, 180, 90);
  // Reversed: servo 180 (parallel to the ground) is 0, servo 30 is 150
  right.setReversed(true);
  right.begin(rightPin, 30, 180, 180);
  left.begin(leftPin, 20, 135, 20);
  grip.begin(gripPin, 0, 180, 0);
#endif
}

MeArmServo &MeArmJoints::joint(uint8_t i){
  return i == 0 ? base : i == 1 ? right : i == 2 ? left : grip;
}

void MeArmJoints::moveToCentre(){
  for(uint8_t i = 0; i < 4; i++) joint(i).moveToCentre();
}

void MeArmJoints::updateServos(){
  for(uint8_t i = 0; i < 4; i++) joint(i).update();
}

bool MeArmJoints::servosReady(){
  return base.ready() && right.ready() && left.ready() && grip.ready();
}

// Smooth move several joints at once. All joints finish together: the
// duration is set by the joint with the furthest to go (or durationMs if
// given). Pass NAN for a joint to leave it where it is.
void MeArmJoints::smoothMoveJointsTo(float baseAngle, float rightAngle, float leftAngle, float gripAngle, unsigned long durationMs){
  if(durationMs == 0){
    if(!isnan(baseAngle))  durationMs = max(durationMs, base.smoothDuration(baseAngle));
    if(!isnan(rightAngle)) durationMs = max(durationMs, right.smoothDuration(rightAngle));
    if(!isnan(leftAngle)) durationMs = max(durationMs, left.smoothDuration(leftAngle));
    if(!isnan(gripAngle))  durationMs = max(durationMs, grip.smoothDuration(gripAngle));
  }
  if(!isnan(baseAngle))  base.smoothMoveTo(baseAngle, durationMs);
  if(!isnan(rightAngle)) right.smoothMoveTo(rightAngle, durationMs);
  if(!isnan(leftAngle)) left.smoothMoveTo(leftAngle, durationMs);
  if(!isnan(gripAngle))  grip.smoothMoveTo(gripAngle, durationMs);
}

void MeArmJoints::moveServoByPercent(uint8_t servo, float percent){
  switch(servo){
    case BASE_SERVO:
      base.moveByPercent(percent);
      break;
    case RIGHT_SERVO:
      right.moveByPercent(percent);
      break;
    case LEFT_SERVO:
      left.moveByPercent(percent);
      break;
    case GRIP_SERVO:
      grip.moveByPercent(percent);
      break;
  }
}

// rawValues are the four sticks' positions, from 0 to 255 with 128 in the middle
bool MeArmJoints::moveByJoysticks(const uint8_t *rawValues){
  bool changed = false;
  for(uint8_t i=0; i< 4; i++){
    float scaledValue = (rawValues[i] - 128) / 128.0;
    if(scaledValue > JOYSTICK_THRESHOLD || scaledValue < -JOYSTICK_THRESHOLD){
      // remove the threshold
      scaledValue -= (scaledValue < 0 ? -1 : 1) * JOYSTICK_THRESHOLD;
      //move the servo
      moveServoByPercent(i, scaledValue * 2);
      changed = true;
    }
  }
  return changed;
}

void MeArmJoints::getSettings(MeArmSavedSettings &settings){
  for(uint8_t i = 0; i < 4; i++){
    MeArmServo &servo = joint(i);
    settings.limits[i][0] = servo.minLimited() ? servo.getMinAngle() : NAN;
    settings.limits[i][1] = servo.maxLimited() ? servo.getMaxAngle() : NAN;
    settings.calibration[i][0] = servo.calibrated() ? servo.getZeroUs() : NAN;
    settings.calibration[i][1] = servo.calibrated() ? servo.getUsPerDegree() : NAN;
  }
}

void MeArmJoints::useSettings(const MeArmSavedSettings &settings){
  for(uint8_t i = 0; i < 4; i++){
    // Anything damaged is refused, and the joint stays uncalibrated
    joint(i).setCalibration(settings.calibration[i][0], settings.calibration[i][1]);
    float mn = settings.limits[i][0], mx = settings.limits[i][1];
    joint(i).setLimits(isnan(mn) ? -INFINITY : mn, isnan(mx) ? INFINITY : mx);
  }
}
