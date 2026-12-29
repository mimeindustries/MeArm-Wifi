#ifndef MeArm_Serial_h
#define MeArm_Serial_h

// MeArm on a board without WiFi: a Raspberry Pi Pico or Pico 2, or an Arduino
// Uno. It's plugged into a computer, and controlled over USB from the web page
// in the docs folder. The commands are the same as the WiFi firmware's: one
// JSON message on each line.

#include "lib/MeArmJoints.h"
#include "lib/MeArmMessage.h"
#ifdef MEARM_WIFI
  #error "This is for boards without WiFi. To use it on a Pico W, choose the plain Raspberry Pi Pico (or Pico 2) under Tools > Board. For control over WiFi, use the MeArm-Pico-W or MeArm-WiFi example"
#endif

// The page uses this speed too. It's the fastest that works reliably on an Uno
#define MEARM_SERIAL_BAUD 115200

// The longest message is setCalibration or setLimits with all of the joints
#define MEARM_SERIAL_LINE_LENGTH 320

class MeArmSerial : public MeArmJoints {
  public:
    void begin();
    void loop();
    void stop();
    void pause();           // hold the arm part way through a move, until resume() or stop()
    void resume();
    void saveSettings();    // store the current joint limits and calibration in EEPROM
  private:
    // How the settings are stored in EEPROM
    struct SavedBlock {
      uint8_t version;
      MeArmSavedSettings settings;
      uint8_t check;        // written last, so one that was cut short isn't used
    };
    char line[MEARM_SERIAL_LINE_LENGTH + 1];
    uint16_t lineLength = 0;
    bool lineTooLong = false;
    bool moving = false;    // a move command hasn't finished
    char moveId[17];        // and this is its ID
    bool paused = false;
    bool pausedFromBrowser = false;
    SavedBlock saved;
    uint8_t savePosition = sizeof(SavedBlock);   // how much of it has been stored
#ifdef ARDUINO_ARCH_RP2040
    bool hasJoysticks = false;   // reading ones that aren't there could hold everything up
    unsigned long lastJoystickRead = 0;
    void joystickControl();
#endif
    uint8_t checkFor(const SavedBlock &block);
    void loadSettings();
    void storeSettings();
    void receive();
    void handleMessage();
    bool findMove(const MeArmMessage &msg, float *angles);
    bool runCommand(const MeArmMessage &msg);
    void setLimits(const MeArmMessage &msg);
    void setCalibration(const MeArmMessage &msg);
    void checkPause();
    void checkDone();
    // Every reply starts with one of these and finishes with endReply()
    void startReply(const __FlashStringHelper *status, const char *id);
    void endReply();
    void replyError(const __FlashStringHelper *error, const char *id);
    void printKey(const __FlashStringHelper *key, bool first);
    void printJointName(uint8_t joint);
    void printAngles();
    void printLimits();
    void printCalibration();
};

#endif
