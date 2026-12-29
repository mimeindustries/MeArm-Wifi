#ifndef MeArmJoints_h
#define MeArmJoints_h

#include "MeArmBoard.h"
#include "MeArmServo.h"

#define VERSION "2.2.0"

#define JOYSTICK_THRESHOLD 0.3f

#define BASE_SERVO 0
#define RIGHT_SERVO 1
#define GRIP_SERVO 2
#define LEFT_SERVO 3

// The joint limits and calibration that are saved in EEPROM. Raise the
// version if the layout changes.
// The joints are in the order base, right, left, grip.
#define MEARM_SETTINGS_VERSION 2
struct MeArmSavedSettings {
  float limits[4][2];        // {min, max}. NAN is the end of the joint's travel
  float calibration[4][2];   // {zeroUs, usPerDegree}. NAN if it isn't calibrated
};

// The four joints, for both the WiFi and the serial firmware
class MeArmJoints {
  public:
    MeArmJoints();
    MeArmServo base;
    MeArmServo right;
    MeArmServo left;
    MeArmServo grip;
    void setServoPins(uint8_t base, uint8_t right, uint8_t left, uint8_t grip);
    void smoothMoveJointsTo(float base, float right, float left, float grip, unsigned long durationMs = 0);
  protected:
    int basePin;
    int rightPin;
    int leftPin;
    int gripPin;
    void setupServos();
    MeArmServo &joint(uint8_t i);          // in the same order as the settings
    void moveToCentre();
    void updateServos();
    bool servosReady();
    void moveServoByPercent(uint8_t servo, float percent);
    bool moveByJoysticks(const uint8_t *rawValues);   // whether any of them moved a joint
    void getSettings(MeArmSavedSettings &settings);
    void useSettings(const MeArmSavedSettings &settings);
};

#endif
