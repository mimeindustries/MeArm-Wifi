#include "lib/MeArmBoard.h"
#ifndef MEARM_WIFI
#include "MeArm-Serial.h"
#include <EEPROM.h>
#ifdef ARDUINO_ARCH_RP2040
  #include "lib/pcf8591.h"
  static PCF8591 adc(I2C_DATA, I2C_CLOCK, PCF8591_ADDRESS);
#endif

static bool is(const char *text, PGM_P name){
  return strcmp_P(text, name) == 0;
}

void MeArmSerial::begin(){
  Serial.begin(MEARM_SERIAL_BAUD);
  setupServos();
#ifdef ARDUINO_ARCH_RP2040
  EEPROM.begin(256);
  adc.begin();
  hasJoysticks = adc.connected();
#endif
  loadSettings();   // the saved limits and calibration, if any, replace the defaults
  moveToCentre();
}

void MeArmSerial::loop(){
  receive();
  checkPause();
  updateServos();
#ifdef ARDUINO_ARCH_RP2040
  joystickControl();
#endif
  checkDone();
  storeSettings();
}

// ---- Moving -----------------------------------------------------------------

// Hold the arm where it is, part way through a move if there is one, until
// resume(). Moves that arrive while it's paused wait as well.
void MeArmSerial::pause(){
  if(paused) return;
  paused = true;
  pausedFromBrowser = Serial;
  for(uint8_t i = 0; i < 4; i++) joint(i).pause();
}

void MeArmSerial::resume(){
  if(!paused) return;
  paused = false;
  for(uint8_t i = 0; i < 4; i++) joint(i).resume();
}

void MeArmSerial::stop(){
  // Forget the move first, so that it doesn't carry on
  for(uint8_t i = 0; i < 4; i++) joint(i).stop();
  resume();
}

// If the page which paused the arm has gone then nobody is going to resume it,
// and the arm would ignore the next page. Only a Pico can tell. An Uno restarts
// when the next page connects, so it doesn't need to.
void MeArmSerial::checkPause(){
  if(paused && pausedFromBrowser && !Serial) stop();
}

void MeArmSerial::checkDone(){
  if(!moving || paused || !servosReady()) return;
  moving = false;
  startReply(F("complete"), moveId);
  endReply();
}

#ifdef ARDUINO_ARCH_RP2040
void MeArmSerial::joystickControl(){
  if(!hasJoysticks || millis() - lastJoystickRead < 20) return;
  lastJoystickRead = millis();
  uint8_t rawValues[4];
  adc.readSensors(rawValues);
  if(!moveByJoysticks(rawValues)) return;
  startReply(F("notify"), "servoChange");
  printAngles();
  endReply();
}
#endif

// ---- Saving the limits and calibration --------------------------------------

uint8_t MeArmSerial::checkFor(const SavedBlock &block){
  const uint8_t *bytes = (const uint8_t *)&block;
  uint8_t check = 0x5A;
  for(uint8_t i = 0; i < offsetof(SavedBlock, check); i++) check = (check << 1 | check >> 7) ^ bytes[i];
  return check;
}

void MeArmSerial::loadSettings(){
  uint8_t *bytes = (uint8_t *)&saved;
  for(uint8_t i = 0; i < sizeof(saved); i++) bytes[i] = EEPROM.read(i);
  if(saved.version == MEARM_SETTINGS_VERSION && saved.check == checkFor(saved)) useSettings(saved.settings);
}

void MeArmSerial::saveSettings(){
  memset(&saved, 0, sizeof(saved));   // including any gaps, so that the check is always the same
  saved.version = MEARM_SETTINGS_VERSION;
  getSettings(saved.settings);
  saved.check = checkFor(saved);
  savePosition = 0;
}

// The Uno's EEPROM takes 3.4ms to write each byte. Waiting for all of them
// would miss anything that's sent in the meantime, so write one at a time.
void MeArmSerial::storeSettings(){
  if(savePosition >= sizeof(saved)) return;
  const uint8_t *bytes = (const uint8_t *)&saved;
#ifdef ARDUINO_ARCH_RP2040
  while(savePosition < sizeof(saved)){
    EEPROM.write(savePosition, bytes[savePosition]);
    savePosition++;
  }
  EEPROM.commit();
#else
  #ifdef ARDUINO_ARCH_AVR
  if(!eeprom_is_ready()) return;
  #endif
  EEPROM.update(savePosition, bytes[savePosition]);
  savePosition++;
#endif
}

// ---- Commands ---------------------------------------------------------------

void MeArmSerial::receive(){
  while(Serial.available()){
    char c = Serial.read();
    if(c == '\n' || c == '\r'){
      if(lineTooLong) replyError(F("Message too long"), "");
      else if(lineLength){
        line[lineLength] = 0;
        handleMessage();
      }
      lineLength = 0;
      lineTooLong = false;
      return;   // let the arm move before looking at the next one
    }
    if(lineLength < MEARM_SERIAL_LINE_LENGTH) line[lineLength++] = c;
    else lineTooLong = true;
  }
}

void MeArmSerial::handleMessage(){
  MeArmMessage msg;
  if(!msg.parse(line)) return replyError(F("JSON parse error"), "");
  if(!msg.cmd) return replyError(F("No cmd"), msg.id);
  float angles[4];
  if(findMove(msg, angles)){
    // These reply when they start, and again when they finish
    if(moving) return replyError(F("Previous command not finished"), msg.id);
    unsigned long duration = msg.duration > 0 && msg.duration < 3600000 ? msg.duration : 0;
    smoothMoveJointsTo(angles[0], angles[1], angles[2], angles[3], duration);
    moving = true;
    strncpy(moveId, msg.id, sizeof(moveId) - 1);
    moveId[sizeof(moveId) - 1] = 0;
    startReply(F("accepted"), moveId);
    endReply();
  }else if(!runCommand(msg)){
    replyError(F("Command not recognised"), msg.id);
  }
}

// Works out the angles for a command that moves the arm. They're NAN for the
// joints that it leaves alone. False if it isn't one of those commands.
bool MeArmSerial::findMove(const MeArmMessage &msg, float *angles){
  for(uint8_t i = 0; i < 4; i++) angles[i] = NAN;
  if(is(msg.cmd, PSTR("moveJointsTo"))){
    for(uint8_t i = 0; i < 4; i++) angles[i] = msg.joints[i][MeArmMessage::ANGLE];
  }
  else if(is(msg.cmd, PSTR("moveBaseTo"))) angles[0] = msg.arg;
  else if(is(msg.cmd, PSTR("moveRightTo"))) angles[1] = msg.arg;
  else if(is(msg.cmd, PSTR("moveLeftTo"))) angles[2] = msg.arg;
  else if(is(msg.cmd, PSTR("moveGripTo"))) angles[3] = msg.arg;
  // These go to the grip's current limits: open is the low end, close the high end
  else if(is(msg.cmd, PSTR("openGrip"))) angles[3] = grip.getMinAngle();
  else if(is(msg.cmd, PSTR("closeGrip"))) angles[3] = grip.getMaxAngle();
  else return false;
  return true;
}

// The commands that finish straight away. False if there isn't one with that name.
bool MeArmSerial::runCommand(const MeArmMessage &msg){
  enum {NOTHING, VERSION_NUMBER, UPTIME, ANGLES, LIMITS, CALIBRATION} result = NOTHING;
  if(is(msg.cmd, PSTR("ping"))) {}
  else if(is(msg.cmd, PSTR("version"))) result = VERSION_NUMBER;
  else if(is(msg.cmd, PSTR("uptime"))) result = UPTIME;
  else if(is(msg.cmd, PSTR("pause"))) pause();
  else if(is(msg.cmd, PSTR("resume"))) resume();
  else if(is(msg.cmd, PSTR("stop"))) stop();
  else if(is(msg.cmd, PSTR("getServoState"))) result = ANGLES;
  else if(is(msg.cmd, PSTR("getLimits"))) result = LIMITS;
  else if(is(msg.cmd, PSTR("setLimits"))){
    setLimits(msg);
    result = LIMITS;
  }else if(is(msg.cmd, PSTR("resetLimits"))){
    for(uint8_t i = 0; i < 4; i++) joint(i).resetLimits();   // the hard limits from setupServos()
    saveSettings();
    result = LIMITS;
  }
  else if(is(msg.cmd, PSTR("getCalibration"))) result = CALIBRATION;
  else if(is(msg.cmd, PSTR("setCalibration"))){
    setCalibration(msg);
    result = CALIBRATION;
  }else if(is(msg.cmd, PSTR("resetCalibration"))){
    for(uint8_t i = 0; i < 4; i++) joint(i).resetCalibration();
    saveSettings();
    result = CALIBRATION;
  }
  else return false;

  startReply(F("complete"), msg.id);
  switch(result){
    case VERSION_NUMBER: Serial.print(F(",\"msg\":\"" VERSION "\"")); break;
    case UPTIME: Serial.print(F(",\"msg\":")); Serial.print(millis()); break;
    case ANGLES: printAngles(); break;
    case LIMITS: printLimits(); break;
    case CALIBRATION: printCalibration(); break;
    default: break;
  }
  endReply();
  return true;
}

// Any joint, and either end, can be left out to keep its current limit
void MeArmSerial::setLimits(const MeArmMessage &msg){
  for(uint8_t i = 0; i < 4; i++){
    float mn = msg.joints[i][MeArmMessage::MIN], mx = msg.joints[i][MeArmMessage::MAX];
    if(isnan(mn) && isnan(mx)) continue;
    joint(i).setLimits(isnan(mn) ? joint(i).getMinAngle() : mn, isnan(mx) ? joint(i).getMaxAngle() : mx);
  }
  if(msg.save) saveSettings();
}

// Any joint can be left out. A joint keeps its calibration if the new one is
// too far out to be right.
void MeArmSerial::setCalibration(const MeArmMessage &msg){
  for(uint8_t i = 0; i < 4; i++){
    // It's refused if either of them is NAN
    joint(i).setCalibration(msg.joints[i][MeArmMessage::ZERO], msg.joints[i][MeArmMessage::PER_DEGREE]);
  }
  if(msg.save) saveSettings();
}

// ---- Replies ----------------------------------------------------------------

void MeArmSerial::startReply(const __FlashStringHelper *status, const char *id){
  Serial.print(F("{\"status\":\""));
  Serial.print(status);
  Serial.print('"');
  if(*id){
    Serial.print(F(",\"id\":\""));
    Serial.print(id);
    Serial.print('"');
  }
}

void MeArmSerial::endReply(){
  Serial.println('}');
}

void MeArmSerial::replyError(const __FlashStringHelper *error, const char *id){
  startReply(F("error"), id);
  Serial.print(F(",\"msg\":\""));
  Serial.print(error);
  Serial.print('"');
  endReply();
}

void MeArmSerial::printKey(const __FlashStringHelper *key, bool first){
  Serial.print(first ? '{' : ',');
  Serial.print('"');
  Serial.print(key);
  Serial.print(F("\":"));
}

void MeArmSerial::printJointName(uint8_t i){
  printKey(i == 0 ? F("base") : i == 1 ? F("right") : i == 2 ? F("left") : F("grip"), i == 0);
}

void MeArmSerial::printAngles(){
  Serial.print(F(",\"msg\":"));
  for(uint8_t i = 0; i < 4; i++){
    printJointName(i);
    Serial.print(joint(i).getCurrentAngle(), 2);
  }
  Serial.print('}');
}

// travelMin and travelMax are the furthest that the limits can be set to
void MeArmSerial::printLimits(){
  Serial.print(F(",\"msg\":"));
  for(uint8_t i = 0; i < 4; i++){
    printJointName(i);
    printKey(F("min"), true);
    Serial.print(joint(i).getMinAngle(), 2);
    printKey(F("max"), false);
    Serial.print(joint(i).getMaxAngle(), 2);
    printKey(F("travelMin"), false);
    Serial.print(joint(i).getTravelMin(), 2);
    printKey(F("travelMax"), false);
    Serial.print(joint(i).getTravelMax(), 2);
    Serial.print('}');
  }
  Serial.print('}');
}

void MeArmSerial::printCalibration(){
  Serial.print(F(",\"msg\":"));
  for(uint8_t i = 0; i < 4; i++){
    printJointName(i);
    printKey(F("zero"), true);
    Serial.print(joint(i).getZeroUs(), 2);
    printKey(F("perDegree"), false);
    Serial.print(joint(i).getUsPerDegree(), 4);
    Serial.print('}');
  }
  Serial.print('}');
}

#endif //!MEARM_WIFI
