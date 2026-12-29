#include "MeArmServo.h"

MeArmServo::MeArmServo(){
  currentAngle = 0;
  readyTime = 0;
  positionKnown = false;
  _moving = false;
  _paused = false;
  pausedAt = 0;
  msPerDegree = MEARM_SMOOTH_MS_PER_DEGREE;
  lastPulse = -1;
  _pin = -1;
  _minUs = MEARM_SERVO_MIN_US;
  _maxUs = MEARM_SERVO_MAX_US;
  _attached = false;
  lastActive = 0;
  idleTimeout = MEARM_SERVO_IDLE_TIMEOUT_MS;
  offsetAngle = 0;
  reversed = false;
  minAngle = 0;
  maxAngle = 180;
  hardMin = 0;
  hardMax = 180;
  limitMin = -INFINITY;
  limitMax = INFINITY;
  _pulse0 = _minUs;
  _usPerDegree = (_maxUs - _minUs) / 180.0f;
}

void MeArmServo::begin(int pin, int min, int max, int offset, int minUs, int maxUs){
  _pin = pin;
  _minUs = minUs;
  _maxUs = maxUs;
  _pulse0 = minUs;
  _usPerDegree = (maxUs - minUs) / 180.0f;
  _servo.attach(pin, minUs, maxUs);
  _attached = true;
  lastActive = millis();
  readyTime = 0;
  offsetAngle = offset;
  // min/max are the joint's hard limits: nothing can move it beyond them
  if(min > max){ int t = min; min = max; max = t; }
  hardMin = min < 0 ? 0 : min;
  hardMax = max > 180 ? 180 : max;
  applyLimits();   // keeps any limits from before begin()
}

// Commanded angles (what the move commands use) are relative to the offset:
//   normal:   commanded = servo angle - offset
//   reversed: commanded = offset - servo angle
float MeArmServo::toServo(float commanded){
  return reversed ? offsetAngle - commanded : commanded + offsetAngle;
}

float MeArmServo::toCommanded(float servo){
  return reversed ? offsetAngle - servo : servo - offsetAngle;
}

void MeArmServo::setReversed(bool r){
  reversed = r;
}

// The hard limits, cut back to the angles that are within the servo's pulse
// range, so that the joint never claims to be somewhere it can't reach.
float MeArmServo::travelMin(){
  float reach = (_minUs - _pulse0) / _usPerDegree;
  return reach > hardMin ? reach : hardMin;
}

float MeArmServo::travelMax(){
  float reach = (_maxUs - _pulse0) / _usPerDegree;
  return reach < hardMax ? reach : hardMax;
}

// Work out the servo angles that the joint is kept within, from the limits
// given to setLimits(). They're cut back to the joint's travel.
void MeArmServo::applyLimits(){
  float rawMin = toServo(limitMin), rawMax = toServo(limitMax);
  if(rawMin > rawMax){ float t = rawMin; rawMin = rawMax; rawMax = t; }
  float lowest = travelMin(), highest = travelMax();
  if(rawMin < lowest) rawMin = lowest;
  if(rawMax > highest) rawMax = highest;
  if(rawMax < lowest) rawMax = lowest;
  if(rawMin > rawMax) rawMin = rawMax;   // both were outside on the same side
  minAngle = rawMin;
  maxAngle = rawMax;
}

void MeArmServo::setLimits(float minA, float maxA){
  if(minA > maxA){ float t = minA; minA = maxA; maxA = t; }
  // At or past the end of the travel means no limit, so that it follows the
  // travel if the calibration changes it. Before begin() it isn't known yet.
  bool known = _pin >= 0;
  limitMin = known && minA <= getTravelMin() + 0.01f ? -INFINITY : minA;
  limitMax = known && maxA >= getTravelMax() - 0.01f ? INFINITY : maxA;
  applyLimits();
  // If the joint is now outside its limits, ease it back inside
  if(positionKnown){
    if(_moving) targetAngle = clampAngle(targetAngle);
    float inside = clampAngle(currentAngle);
    if(inside != currentAngle) smoothMoveTo(toCommanded(inside));
  }
}

float MeArmServo::getMinAngle(){
  return reversed ? toCommanded(maxAngle) : toCommanded(minAngle);
}

float MeArmServo::getMaxAngle(){
  return reversed ? toCommanded(minAngle) : toCommanded(maxAngle);
}

void MeArmServo::resetLimits(){
  setLimits(-INFINITY, INFINITY);
}

bool MeArmServo::minLimited(){
  return limitMin != -INFINITY;
}

bool MeArmServo::maxLimited(){
  return limitMax != INFINITY;
}

float MeArmServo::getTravelMin(){
  return reversed ? toCommanded(travelMax()) : toCommanded(travelMin());
}

float MeArmServo::getTravelMax(){
  return reversed ? toCommanded(travelMin()) : toCommanded(travelMax());
}

float MeArmServo::clampAngle(float angle){
  if(angle < minAngle) return minAngle;
  if(angle > maxAngle) return maxAngle;
  return angle;
}

void MeArmServo::setPulseRange(int minUs, int maxUs){
  _minUs = minUs;
  _maxUs = maxUs;
  if(_pin >= 0 && _attached) _servo.attach(_pin, minUs, maxUs); // updates the Servo's own clamp
  lastPulse = -1;
  _pulse0 = minUs;
  _usPerDegree = (maxUs - minUs) / 180.0f;
  applyLimits();
  if(positionKnown) writeAngle(clampAngle(currentAngle));
}

// Change what the joint calls its position without moving it, unless that
// turns out to be outside its limits.
void MeArmServo::useCalibration(float pulse0, float usPerDegree){
  float pulse = _pulse0 + currentAngle * _usPerDegree;
  _pulse0 = pulse0;
  _usPerDegree = usPerDegree;
  _moving = false;
  applyLimits();
  if(!positionKnown) return;
  currentAngle = (pulse - _pulse0) / _usPerDegree;
  float inside = clampAngle(currentAngle);
  if(inside != currentAngle) smoothMoveTo(toCommanded(inside));
}

bool MeArmServo::setCalibration(float zeroUs, float usPerDegree){
  if(!isfinite(zeroUs) || !isfinite(usPerDegree)) return false;
  float normal = (_maxUs - _minUs) / 180.0f;
  float slope = reversed ? -usPerDegree : usPerDegree;
  float pulse0 = zeroUs + usPerDegree * toCommanded(0);
  // Servos vary by a few percent, and refitting the horn fixes anything bigger than a notch or two
  if(slope < normal * MEARM_CALIBRATION_MIN_SCALE || slope > normal * MEARM_CALIBRATION_MAX_SCALE) return false;
  if(fabsf(pulse0 + slope * 90 - (_minUs + _maxUs) / 2.0f) > normal * MEARM_CALIBRATION_MAX_OFFSET) return false;
  useCalibration(pulse0, slope);
  return true;
}

void MeArmServo::resetCalibration(){
  useCalibration(_minUs, (_maxUs - _minUs) / 180.0f);
}

bool MeArmServo::calibrated(){
  return _pulse0 != _minUs || _usPerDegree != (_maxUs - _minUs) / 180.0f;
}

float MeArmServo::getZeroUs(){
  return _pulse0 + toServo(0) * _usPerDegree;
}

float MeArmServo::getUsPerDegree(){
  return reversed ? -_usPerDegree : _usPerDegree;
}

void MeArmServo::startPulses(int pulse){
#if defined(ESP8266) || defined(ESP32) || defined(ARDUINO_ARCH_RP2040)
  _servo.attach(_pin, _minUs, _maxUs, pulse);
#else
  // Arduino's own Servo library remembers the pulse width, so set it first
  _servo.writeMicroseconds(pulse);
  _servo.attach(_pin, _minUs, _maxUs);
#endif
  _attached = true;
}

void MeArmServo::stopPulses(){
#ifdef ARDUINO_ARCH_AVR
  // Detaching in the middle of a pulse would leave the pin on, so leave it
  // until the next time round the loop
  noInterrupts();
  if(!digitalRead(_pin)){
    _servo.detach();
    _attached = false;
  }
  interrupts();
#else
  _servo.detach();
  _attached = false;
#endif
}

// Write as microseconds rather than whole degrees so the slow ends of an
// S-curve move in small steps instead of visible 1 degree jumps.
void MeArmServo::writeAngle(float angle){
  currentAngle = angle;
  int pulse = (int)(_pulse0 + angle * _usPerDegree + 0.5f);
  lastActive = millis();
  if(!_attached){
    // Timed out: start the pulses again, straight at the new position
    startPulses(pulse);
    lastPulse = pulse;
    return;
  }
  if(pulse != lastPulse){
    _servo.writeMicroseconds(pulse);
    lastPulse = pulse;
  }
}

void MeArmServo::moveToCentre(){
  setCurrentAngle(minAngle + (maxAngle - minAngle)/2);
}

// Immediate move. Cancels any smooth move in progress.
void MeArmServo::setCurrentAngle(float angle){
  float diff = positionKnown ? fabsf(angle - currentAngle) : 180;
  _moving = false;
  positionKnown = true;
  writeAngle(clampAngle(angle));
  readyTime = millis() + (unsigned long)(diff * 2.5); //approx 2.5ms / degree
}

float MeArmServo::getCurrentAngle(){
  return toCommanded(currentAngle);
}

void MeArmServo::moveToAngle(float angle){
  setCurrentAngle(toServo(angle));
}

void MeArmServo::setSpeed(float ms){
  if(ms > 0) msPerDegree = ms;
}

unsigned long MeArmServo::smoothDuration(float angle){
  float distance = fabsf(clampAngle(toServo(angle)) - currentAngle);
  unsigned long ms = (unsigned long)(distance * msPerDegree);
  return ms < MEARM_SMOOTH_MIN_MS ? MEARM_SMOOTH_MIN_MS : ms;
}

// Move from the current position to `angle` along an S-curve: speed ramps up
// from zero, peaks halfway, and ramps back down to zero at the target.
void MeArmServo::smoothMoveTo(float angle, unsigned long durationMs){
  float target = clampAngle(toServo(angle));
  if(!positionKnown){
    // Nothing to ease from on the first move after power-up
    setCurrentAngle(target);
    return;
  }
  if(fabsf(target - currentAngle) < 0.05f){
    // Already there, but start the pulses again if it had timed out, so that it holds the position
    _moving = false;
    writeAngle(currentAngle);
    return;
  }
  if(durationMs == 0) durationMs = smoothDuration(angle);
  startAngle = currentAngle;   // starts from wherever it is now, even mid-move
  targetAngle = target;
  moveStart = millis();
  moveDuration = durationMs;
  pausedAt = moveStart;   // if it's paused then this waits to start
  _moving = true;
}

void MeArmServo::setIdleTimeout(unsigned long ms){
  idleTimeout = ms;
  lastActive = millis();
}

bool MeArmServo::attached(){
  return _attached;
}

void MeArmServo::update(){
  if(!_moving || _paused){
    // Idle timeout: stop pulsing a servo that hasn't been moved for a while.
    // Note detach() blocks for one 20ms servo frame on ESP8266.
    if(_attached && idleTimeout && _pin >= 0 && millis() - lastActive >= idleTimeout){
      stopPulses();
    }
    return;
  }
  unsigned long elapsed = millis() - moveStart;
  if(elapsed >= moveDuration){
    _moving = false;
    writeAngle(targetAngle);
    readyTime = millis() + 20; // let the servo settle on the final position
    return;
  }
  float t = (float)elapsed / moveDuration;
  // Quintic smootherstep: 6t^5 - 15t^4 + 10t^3. Velocity and acceleration
  // are both zero at the start and end, so there is no jerk on the arm.
  float s = t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
  writeAngle(startAngle + (targetAngle - startAngle) * s);
}

void MeArmServo::pause(){
  if(_paused) return;
  _paused = true;
  pausedAt = millis();
}

// Carry on from the same point in the move
void MeArmServo::resume(){
  if(!_paused) return;
  _paused = false;
  moveStart += millis() - pausedAt;
}

void MeArmServo::stop(){
  _moving = false;
}

bool MeArmServo::moving(){
  return _moving;
}

void MeArmServo::moveByDegrees(float angle){
  setCurrentAngle(currentAngle + angle);
}

void MeArmServo::moveByPercent(float percent){
  setCurrentAngle(currentAngle + (((maxAngle - minAngle) / 100.0 ) * percent));
}

bool MeArmServo::ready(){
  return !_moving && millis() >= readyTime;
}
