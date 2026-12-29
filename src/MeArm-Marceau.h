#ifndef __MeArm_Marceau_h__
#define __MeArm_Marceau_h__

#include "lib/MeArmJoints.h"
#ifndef MEARM_WIFI
  #error "This board doesn't have WiFi, so use MeArm-Serial.h (File > Examples > MeArm > MeArm-Serial) instead"
#endif
#include "lib/pcf8591.h"
#include "lib/Discovery.h"
#include <Marceau.h>   // includes the board's WiFi library
#ifdef ESP8266
  // Over-the-air updates (updateFirmware / updateUI) are ESP8266 only
  #include <ESP8266httpUpdate.h>
#endif

// Supported boards: the MeArm WiFi board (ESP8266), and the Raspberry Pi
// Pico W / Pico 2 W (arduino-pico core). The pins are in lib/MeArmBoard.h.
// Before 2.2.0 there were only limits
#define MEARM_LIMITS_VERSION 1
struct MeArmSavedLimits {
  float limits[4][2];
};

static void _moveJointsTo(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _openGrip(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _closeGrip(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _moveBaseTo(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _moveRightTo(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _moveLeftTo(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _moveGripTo(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _getServoState(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _version(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _pause(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _resume(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _stop(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _setLimits(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _getLimits(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _resetLimits(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _setCalibration(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _getCalibration(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
static void _resetCalibration(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);

#ifdef ESP8266
static void _updateFirmware(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
static void _updateUI(ArduinoJson::JsonObject &inJson, ArduinoJson::JsonObject &outJson);
#endif //ESP8266

class MeArm : public MeArmJoints {
  public:
    MeArm();
    void begin();
    void loop();
    static MeArm getMeArmInstance();
    void getServoState(ArduinoJson::JsonObject &input, ArduinoJson::JsonObject &output);
    static MeArm * mainInstance;
    void stop();
    void pause();           // hold the arm part way through a move, until resume() or stop()
    void resume();
    void getLimits(ArduinoJson::JsonObject &output);
    void getCalibration(ArduinoJson::JsonObject &output);
    bool saveSettings();    // store the current joint limits and calibration in EEPROM
    bool loadSettings();    // apply the saved ones; false if none are saved
    bool saveLimits();      // the names of these before there was a calibration
    bool loadLimits();
    void resetLimits();     // back to the default limits, and save those
    void resetCalibration(); // back to uncalibrated, and save that
    void updateFirmware();
    void updateHandler();
    void updateUI();
    boolean _updateFWflag = false;
    boolean _updateUIflag = false;
  private:
    long adcNextSample = 0;
    long nextDiscovery = 0;
    bool paused = false;
    bool pausedFromBrowser = false;
    void checkPause();
    void joystickControl();
    void checkDone();
    void generateAPName(char * name);
    void sendDiscovery();
};
    
#endif